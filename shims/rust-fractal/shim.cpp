// https://github.com/rust-fractal/rust-fractal-core

#include "bench_plugin.h"

#include <cstdint>
#include <cstdlib>
#include <string>

// See src/lib.rs
extern "C" {
void *rust_fractal_create(const char *re, const char *im, const char *radius,
                          std::uint32_t width, std::uint32_t height,
                          std::uint32_t iterations);
void rust_fractal_render(const void *state, float *out);
void rust_fractal_destroy(void *state);
}

namespace {
int supports(const bench_view *view) {
  return view->power == 2 && view->height > 1;
}

void *prepare(const bench_view *view) {
  setenv("RAYON_NUM_THREADS", std::to_string(view->threads).c_str(), 1);
  return rust_fractal_create(view->re, view->im, view->radius, view->width,
                             view->height, view->max_iterations);
}

int render(void *state, float *out, bench_timing *) {
  rust_fractal_render(state, out);
  return 0;
}

const bench_variant variants[] = {
    {"rust-fractal", 0, supports, prepare, render, rust_fractal_destroy},
};
} // namespace

const bench_variant *bench_plugin(int *count) {
  *count = 1;
  return variants;
}
