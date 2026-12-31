// https://github.com/cbotx/Mandelbrot-Explorer

#include "bench_plugin.h"

#include "mandel_perturbation.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <omp.h>
#include <vector>

namespace {
struct state {
  const bench_view &view;
  int precision;
  mpf_t re, im, scale;
  std::vector<float> iterations;
};

int supports(const bench_view *view) {
  return view->power == 2 && view->width > 1 && view->height > 1;
}

void destroy(void *p) {
  auto *s = static_cast<state *>(p);
  mpf_clears(s->re, s->im, s->scale, nullptr);
  delete s;
}

void *prepare(const bench_view *view) {
  // It prints a message for each render
  std::cout.rdbuf(nullptr);
  omp_set_num_threads(view->threads);

  // By default, it moves the reference to a minibrot below 1e-280, and doesn't use
  // BLA if this is smaller than a pixel. This is over 10 times slower, and isn't
  // needed to get the correct image.
  setenv("MANDEL_PERIODIC", "0", 0);

  // Its own renderer uses 64 bits more than the scale
  const int precision = int(std::max(0.0, -view->log2_radius)) + 64;
  mpf_set_default_prec(precision);
  auto *s = new state{*view, precision, {}, {}, {}, {}};
  mpf_inits(s->re, s->im, s->scale, nullptr);
  s->iterations.resize(std::size_t(view->width) * view->height);

  mpf_t pixel;
  mpf_init(pixel);
  if (mpf_set_str(s->re, view->re, 10) || mpf_set_str(s->im, view->im, 10) ||
      mpf_set_str(pixel, view->radius, 10)) {
    destroy(s);
    return nullptr;
  }
  mpf_mul_ui(pixel, pixel, 2);
  mpf_div_ui(pixel, pixel, std::min(view->width, view->height));

  // The first and last columns are 2/scale from its center, so this makes the
  // columns one pixel apart. The rows are only the same distance apart if the
  // image is square, so render() uses the first rows of a square image.
  mpf_mul_ui(s->scale, pixel, view->width - 1);
  mpf_ui_div(s->scale, 4, s->scale);

  // Move the center of the square, so that these are the same points as ours
  mpf_div_ui(pixel, pixel, 2);
  mpf_sub(s->re, s->re, pixel);
  const int rows = view->width - view->height + 1;
  mpf_mul_ui(pixel, pixel, std::abs(rows));
  (rows > 0 ? mpf_add : mpf_sub)(s->im, s->im, pixel);
  mpf_clear(pixel);
  return s;
}

int render(void *p, float *out, bench_timing *) {
  auto &s = *static_cast<state *>(p);
  const int w = s.view.width, h = s.view.height;
  std::fill(s.iterations.begin(), s.iterations.end(), EMPTYPIXEL);
  Mandel mandel(w, h, s.view.max_iterations, 1, s.iterations.data());
  mandel.setPrecision(s.precision);
  mandel.Compute(s.re, s.im, s.scale, s.view.max_iterations, 0, w);
  // The first row has the smallest imaginary part. Points in the set are negative.
  for (int y = 0; y < h; ++y) {
    const float *row = s.iterations.data() + std::size_t(h - 1 - y) * w;
    std::transform(row, row + w, out + std::size_t(y) * w,
                   [](float n) { return std::max(n, 0.0f); });
  }
  return 0;
}

const bench_variant variants[] = {
    {"mandelbrot-explorer", 0, supports, prepare, render, destroy},
};
} // namespace

const bench_variant *bench_plugin(int *count) {
  *count = 1;
  return variants;
}
