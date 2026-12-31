// https://fraktaler.mathr.co.uk

#include "bench_plugin.h"

#include "engine.h"
#include "param.h"
#include "render.h"
#include "softfloat.h"
#include "wisdom.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {
struct state {
  const bench_view &view;
  param par;
  wlookup lookup;
};

// Copies the number of iterations of each tile
struct copy_hooks : hooks {
  const bench_view &view;
  float *out;
  copy_hooks(const bench_view &view, float *out) : view(view), out(out) {}

  void tile(int, int, int tx, int ty, int, const struct tile *data) override {
    const int x0 = int(tx * data->width), y0 = int(ty * data->height);
    const int w = int(std::min<coord_t>(data->width, view.width - x0));
    const int h = int(std::min<coord_t>(data->height, view.height - y0));
    for (int y = 0; y < h; ++y) {
      // Its first row has the smallest imaginary part
      float *row = out + std::size_t(view.height - 1 - y0 - y) * view.width + x0;
      for (int x = 0; x < w; ++x) {
        const auto k = y * data->width + x;
        constexpr std::uint32_t bias = 1024, in_set = ~std::uint32_t(0);
        const auto n = data->N0[k];
        row[x] = n == in_set ? 0 : float(n - bias) + data->NF[k];
      }
    }
  }
};

int supports(const bench_view *view) {
  // The exponents of floatexp<float, int> have 24 bits
  return view->power >= 2 && view->log2_radius > -(1 << 22);
}

void *prepare(const bench_view *view) {
  auto *s = new state{*view, {}, {}};
  auto &par = s->par;
  auto &p = par.p;
  p.image.width = view->width;
  p.image.height = view->height;
  p.formula.per[0].power = view->power;
  post_edit_formula(par);

  p.bailout.iterations = view->max_iterations;
  p.bailout.maximum_reference_iterations = view->max_iterations;
  p.bailout.maximum_perturb_iterations = view->max_iterations;
  p.bailout.maximum_bla_steps = view->max_iterations;

  // The same precision as unstring_locs(). The height of the view is 4 / zoom.
  const auto precision = mpfr_prec_t(
      24 + std::max(0.0, std::log2(view->height) + 1 - view->log2_radius));
  mpreal::set_default_prec(precision);
  const mpreal radius(view->radius, precision);
  const mpreal pixel = 2 * radius / std::min(view->width, view->height);
  const mpreal zoom = 4 / (pixel * view->height);
  par.zoom = floatexp<float, int>(zoom);

  // It calculates the middle of each pixel, instead of the corner
  par.center.x = mpreal(view->re, precision) +
                 pixel * (view->width / 2.0 - view->width / 2 - 0.5);
  par.center.y = mpreal(view->im, precision) -
                 pixel * (view->height / 2.0 - view->height / 2 - 0.5);
  set_reference_to_image_center(par);

  // Choose the fastest type of number with enough range. By default it guesses
  // their speeds until it has benchmarked them, which takes minutes. Its guess
  // is wrong for deep views, where long double is several times faster than
  // floatexp. In shallow views, float isn't faster than double, but it isn't
  // precise enough and many pixels are wrong.
  wisdom w;
  wisdom_default(w);
  count_t spacing, pixel_precision;
  get_required_precision(par, spacing, pixel_precision);
  for (auto type : {nt_double, nt_longdouble, nt_doubleexp}) {
    s->lookup = wisdom_lookup(w, {type}, spacing, pixel_precision);
    if (s->lookup.nt != nt_none)
      break;
  }
  if (s->lookup.nt == nt_none) {
    delete s;
    return nullptr;
  }
  return s;
}

void destroy(void *p) { delete static_cast<state *>(p); }

int render_view(void *p, float *out, bench_timing *) {
  auto &s = *static_cast<state *>(p);
  std::vector<progress_t> progress(s.par.opss.size() * 2 + 2);
  volatile bool running = true;
  copy_hooks h(s.view, out);
  // Always recalculates the reference orbit, due to the default options
  render(s.lookup, s.par, &h, true, progress.data(), &running);
  return 0;
}

const bench_variant variants[] = {
    {"fraktaler-3", 0, supports, prepare, render_view, destroy}};
} // namespace

const bench_variant *bench_plugin(int *count) {
  *count = 1;
  return variants;
}
