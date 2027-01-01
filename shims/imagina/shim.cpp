// https://github.com/5E-324/Imagina

#include "bench_plugin.h"

#include "Includes.h"

#include <algorithm>
#include <atomic>
#include <stdexcept>

// These are defined in source files that contain the user interface, or other
// fractals. We only need the parts that are used by HInfLAEvaluator.
FractalContext::FractalContext() {}
void SetWorkerPriority() {}

Reference::~Reference() {}
Evaluator::~Evaluator() {}
void Evaluator::FreeReference(Reference *reference) { delete reference; }
Evaluator::FeatureFinder *Evaluator::GetFeatureFinder() { return nullptr; }
size_t Evaluator::SaveReference(std::ostream &, const Reference *) { return 0; }
size_t Evaluator::LoadReference(std::istream &, Reference *&) { return 0; }

Evaluator::Feature::~Feature() {}
std::wstring_view Evaluator::Feature::Name() { return {}; }
std::wstring_view Evaluator::Feature::Information() { return {}; }
IntIter Evaluator::Feature::ItLimForZoomLevel(HRReal) { return 0; }
bool Evaluator::Feature::GetRadius(HRReal &) { return false; }
bool Evaluator::Feature::CanLocatePrecisely() { return false; }

Evaluator::FeatureFinder::~FeatureFinder() {}
Evaluator::FeatureFinder::PreciseLocatingTask *
Evaluator::FeatureFinder::CreatePreciseLocatingTask(Feature *, size_t,
                                                    const Coordinate &) {
  return nullptr;
}
bool Evaluator::FeatureFinder::LocatePrecisely(Feature *, size_t, Coordinate &,
                                               const Coordinate &) {
  return false;
}
std::string_view
Evaluator::FeatureFinder::PreciseLocatingTask::GetDetailedProgress() {
  return {};
}

namespace {
constexpr int group_size = 2; // It calculates 2x2 pixels at once

struct state {
  const bench_view &view;
  EvaluationParameters parameters;
  HRReal pixel;
};

// Tells it which pixels to calculate
class pixel_source : public PixelManager {
public:
  pixel_source(const state &s, float *out)
      : s(s), out(out), columns((s.view.width + 1) / group_size),
        rows((s.view.height + 1) / group_size) {}

  GroupedRasterizingInterface &GetGroupedInterface(size_t size) override {
    if (size != group_size * group_size)
      throw std::logic_error("unexpected group size");
    return *new interface(*this);
  }
  void FreeInterface(GroupedRasterizingInterface &i) override { delete &i; }

  // Unused
  void Clear() override {}
  void UpdateRelativeCoordinate(HRReal, HRReal) override {}
  void SetLocation(RelLocation &) override {}
  void Begin() override {}
  RasterizingInterface &GetInterface() override {
    throw std::logic_error("not implemented");
  }
  bool Completed() override { return true; }
  void GetTextures(TextureDescription *, size_t, size_t &) override {}

private:
  // One for each thread
  class interface : public GroupedRasterizingInterface {
  public:
    explicit interface(pixel_source &p) : p(p) {}

    size_t GetCoordinate(HRReal *re, HRReal *im) override {
      if (group == group_end) {
        constexpr std::int64_t batch = 16;
        group = p.next.fetch_add(batch, std::memory_order_relaxed);
        group_end = group + batch;
      }
      if (group >= std::int64_t(p.columns) * p.rows) {
        group = group_end = 0;
        return 0;
      }
      const auto &view = p.s.view;
      const int x0 = int(group % p.columns) * group_size;
      const int y0 = int(group / p.columns) * group_size;
      ++group;
      count = 0;
      for (int y = y0; y < std::min(y0 + group_size, view.height); ++y)
        for (int x = x0; x < std::min(x0 + group_size, view.width); ++x) {
          re[count] = p.s.pixel * (x - view.width / 2);
          im[count] = p.s.pixel * (view.height / 2 - y);
          index[count++] = std::size_t(y) * view.width + x;
        }
      return count;
    }

    void WriteResults(SRReal *values) override {
      const auto max = p.s.view.max_iterations;
      for (size_t i = 0; i < count; ++i)
        p.out[index[i]] = values[i] >= max ? 0 : float(values[i]);
    }

  private:
    pixel_source &p;
    std::int64_t group = 0, group_end = 0;
    size_t count = 0;
    size_t index[group_size * group_size];
  };

  const state &s;
  float *out;
  int columns, rows;
  std::atomic<std::int64_t> next = 0;
};

int supports(const bench_view *view) {
#ifdef __x86_64__
  if (!__builtin_cpu_supports("avx2") || !__builtin_cpu_supports("fma"))
    return false;
#endif
  return view->power == 2;
}

void *prepare(const bench_view *view) {
  const int shorter = std::min(view->width, view->height);
  const auto precision = mp_bitcnt_t(
      64 + std::max(0.0, std::log2(shorter) - view->log2_radius));
  SetDefaultPrecision(precision);

  const HPReal radius(view->radius, precision);
  auto *s = new state{*view};
  s->pixel = HRReal(HPReal(2 * radius / shorter));
  s->parameters.MaxIterations = view->max_iterations;
  s->parameters.CenterCoordinate = {HPReal(view->re, precision),
                                    HPReal(view->im, precision)};
  const RelLocation location{0.0, 0.0, s->pixel * (view->height * 0.5)};
  s->parameters.Location = location;

  FContext.CurrentLocation = location;
  FContext.RenderLocation = location;
  FContext.EvalLocation = location;
  FContext.ImageWidth = view->width;
  FContext.ImageHeight = view->height;

  // Calculate the number of iterations, instead of the distance to the set
  FContext.UsingDE = false;
  // This replaces some pixels with an average of random points nearby, instead of
  // calculating them
  Global::HighQuality = false;

  Computation::Init(); // Starts a thread for each CPU
  return s;
}

void destroy(void *p) { delete static_cast<state *>(p); }

int render(void *p, float *out, bench_timing *) {
  auto &s = *static_cast<state *>(p);
  // A new one, because it keeps its memory
  HInfLAEvaluator evaluator;

  auto *reference_task = evaluator.CreateReferenceTask(s.parameters);
  auto *context = Computation::AddTask(reference_task);
  context->Wait();
  auto *reference = reference_task->reference;
  context->Release();
  if (!reference)
    return 1;

  pixel_source pixels(s, out);
  Computation::AddTask(
      evaluator.CreateEvaluationTask(s.parameters, &pixels, reference))
      ->WaitAndRelease();
  evaluator.FreeReference(reference);
  return 0;
}

const bench_variant variants[] = {
    {"imagina", 0, supports, prepare, render, destroy}};
} // namespace

const bench_variant *bench_plugin(int *count) {
  *count = 1;
  return variants;
}
