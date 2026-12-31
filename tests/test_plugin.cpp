// Libraries that behave badly, and one which runs a command

#include "bench_plugin.h"
#include "command.hpp"

#include <csignal>
#include <cstdlib>
#include <thread>

namespace {
int always(const bench_view *) { return 1; }
int never(const bench_view *) { return 0; }

struct state {
  const bench_view *view;
  double overhead = 0;
  bench::memory_file file;
};

void *prepare(const bench_view *view) { return new state{view}; }
void *prepare_fails(const bench_view *) { return nullptr; }
void destroy(void *p) { delete static_cast<state *>(p); }

int good(void *p, float *out, bench_timing *) {
  const auto &view = *static_cast<state *>(p)->view;
  std::fill_n(out, view.width * view.height, 1.0f);
  return 0;
}
int fails(void *, float *, bench_timing *) { return 1; }
int crashes(void *, float *, bench_timing *) {
  raise(SIGSEGV);
  return 0;
}
int hangs(void *, float *, bench_timing *) {
  for (;;)
    std::this_thread::sleep_for(std::chrono::seconds(1));
}

// See fake_renderer.sh. The depth is the time to render, in milliseconds.
std::vector<std::string> arguments(const state &s, int depth) {
  return {FAKE_RENDERER, std::to_string(depth), s.file.path()};
}
void *prepare_command(const bench_view *view) {
  auto *s = new state{view};
  s->overhead = bench::measure_overhead(arguments(*s, 0));
  return s->overhead < 0 ? nullptr : s;
}
int command(void *p, float *out, bench_timing *timing) {
  auto &s = *static_cast<state *>(p);
  const auto r = bench::run_command(arguments(s, s.view->max_iterations));
  timing->seconds = r.seconds;
  timing->overhead = s.overhead;
  good(p, out, timing);
  return !(r.ok && r.output == "done\n" && s.file.read() == "image\n");
}
int missing_command(void *, float *, bench_timing *) {
  return !bench::run_command({"/nonexistent/command"}).ok;
}

const bench_variant variants[] = {
    {"mandelbrot", 0, always, prepare, good, destroy},
    {"unsupported", 0, never, prepare, good, destroy},
    {"prepare-fails", 0, always, prepare_fails, good, destroy},
    {"fails", 0, always, prepare, fails, destroy},
    {"crashes", 0, always, prepare, crashes, destroy},
    {"hangs", 0, always, prepare, hangs, destroy},
    {"command", BENCH_COMMAND, always, prepare_command, command, destroy},
    {"missing-command", 0, always, prepare, missing_command, destroy},
};
} // namespace

const bench_variant *bench_plugin(int *count) {
  *count = std::size(variants);
  return variants;
}
