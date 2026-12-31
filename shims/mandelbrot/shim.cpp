// https://github.com/calum74/mandelbrot

#include "bench_plugin.h"

#include "fractal_calculation.hpp"
#include "mandelbrot.hpp"

#include <atomic>
#include <exception>
#include <sstream>
#include <thread>
#include <vector>

namespace {
struct state {
  const bench_view &view;
  const fractals::fractal &fractal;
  fractals::view_coords coords;
};

const fractals::fractal *find_fractal(int power) {
  switch (power) {
  case 2:
    return &mandelbrot_fractal;
  case 3:
    return &mandelbrot3_fractal;
  case 4:
    return &mandelbrot4_fractal;
  case 5:
    return &mandelbrot5_fractal;
  case 6:
    return &mandelbrot6_fractal;
  case 7:
    return &mandelbrot7_fractal;
  default:
    return nullptr;
  }
}

int supports(const bench_view *view) {
  // See view_coords::min_radius()
  return find_fractal(view->power) && view->log2_radius > -33219;
}

void *prepare(const bench_view *view) {
  auto *s = new state{*view, *find_fractal(view->power), {}};
  std::stringstream(view->re) >> s->coords.x;
  std::stringstream(view->im) >> s->coords.y;
  std::stringstream(view->radius) >> s->coords.r;
  s->coords.max_iterations = view->max_iterations;
  return s;
}

void destroy(void *p) { delete static_cast<state *>(p); }

// Uses an orbit tree
int render_tree(void *p, float *out, bench_timing *) {
  auto &s = *static_cast<state *>(p);
  const int w = s.view.width, h = s.view.height;
  std::atomic<bool> stop = false;
  // A new factory, because it would reuse the reference orbit
  auto factory = s.fractal.create();
  auto calculation = factory->create(s.coords, w, h, stop);
  const std::vector<char> needed(std::size_t(w) * h, 1);
  const bool supported = calculation->calculate_tiles(
      needed, s.view.threads, stop, [&](auto points) {
        for (auto &point : points)
          out[std::size_t(point.y) * w + point.x] = float(point.value.value);
      });
  return !supported;
}

// Calculates each pixel separately, using bilinear approximation
int render_pixels(void *p, float *out, bench_timing *) {
  auto &s = *static_cast<state *>(p);
  const int w = s.view.width, h = s.view.height;
  std::atomic<bool> stop = false;
  auto factory = s.fractal.create();
  auto calculation = factory->create(s.coords, w, h, stop);
  std::atomic<int> next = 0;
  std::vector<std::jthread> threads;
  for (int i = 0; i < s.view.threads; ++i)
    threads.emplace_back([&] {
      for (int y; (y = next++) < h;)
        for (int x = 0; x < w; ++x)
          out[std::size_t(y) * w + x] = float(calculation->calculate(x, y));
    });
  return 0;
}

const bench_variant variants[] = {
    {"mandelbrot", 0, supports, prepare, render_tree, destroy},
    {"mandelbrot-pixel", 0, supports, prepare, render_pixels, destroy},
};
} // namespace

const bench_variant *bench_plugin(int *count) {
  *count = std::size(variants);
  return variants;
}
