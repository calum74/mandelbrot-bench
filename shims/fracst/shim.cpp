// https://github.com/alexcrisan1611/fracst

#include "bench_plugin.h"

#include <cstdint>
#include <cstdlib>
#include <string>

// See src/lib.rs
extern "C" {
void *fracst_create(const char *re, const char *im, const char *radius,
                    std::uint32_t width, std::uint32_t height,
                    std::uint64_t iterations);
bool fracst_render(void *state, float *out);
void fracst_destroy(void *state);
}

namespace {
int supports(const bench_view *view) { return view->power == 2; }

void *prepare(const bench_view *view) {
  setenv("RAYON_NUM_THREADS", std::to_string(view->threads).c_str(), 1);
  return fracst_create(view->re, view->im, view->radius, view->width,
                       view->height, view->max_iterations);
}

int render(void *state, float *out, bench_timing *) {
  return !fracst_render(state, out);
}

const bench_variant variants[] = {
    {"fracst", 0, supports, prepare, render, fracst_destroy},
};
} // namespace

const bench_variant *bench_plugin(int *count) {
  *count = 1;
  return variants;
}
