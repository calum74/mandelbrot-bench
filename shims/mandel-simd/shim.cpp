// https://github.com/skeeto/mandel-simd

#include "bench_plugin.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <thread>
#include <vector>

extern "C" {
#include "mandel.h"
void mandel_avx(unsigned char *image, const struct spec *s);
}

namespace {
struct state {
  const bench_view &view;
  double left, top, pixel; // The top left pixel, and the distance to the next
  int stride;
  std::vector<unsigned char> rgb;
};

double pixel_size(const bench_view *view) {
  return 2 * std::exp2(view->log2_radius) / std::min(view->width, view->height);
}

int supports(const bench_view *view) {
  // It uses single precision, so several pixels would have the same coordinates
  // in a deep view. It also counts using floats.
  const double size = std::max({std::abs(std::atof(view->re)),
                                std::abs(std::atof(view->im)), 0.5});
  return view->power == 2 && view->max_iterations < (1 << 24) &&
         pixel_size(view) > 2 * size * 0x1p-23;
}

void *prepare(const bench_view *view) {
  const double pixel = pixel_size(view);
  // It always writes 8 pixels at once
  const int stride = (view->width + 7) / 8 * 8;
  return new state{
      *view,
      std::atof(view->re) - view->width / 2 * pixel,
      std::atof(view->im) + view->height / 2 * pixel,
      pixel,
      stride,
      std::vector<unsigned char>(std::size_t(3) * stride * view->height)};
}

void destroy(void *p) { delete static_cast<state *>(p); }

int render(void *p, float *out, bench_timing *) {
  auto &s = *static_cast<state *>(p);
  const int w = s.view.width, h = s.view.height;

  // The library uses OpenMP to do this. It isn't always available, so call it for
  // each row instead, which has the same schedule.
  std::atomic<int> next = 0;
  std::vector<std::jthread> threads;
  for (int i = 0; i < s.view.threads; ++i)
    threads.emplace_back([&] {
      for (int y; (y = next++) < h;) {
        const float im = float(s.top - y * s.pixel);
        const spec row{s.stride,
                       1,
                       256,
                       {float(s.left), float(s.left + s.stride * s.pixel)},
                       {im, im},
                       s.view.max_iterations};
        auto *rgb = s.rgb.data() + std::size_t(3) * y * s.stride;
        mandel_avx(rgb, &row);
        // The brightness is the square root of the number of iterations, which
        // isn't precise enough to recover it
        for (int x = 0; x < w; ++x)
          out[std::size_t(y) * w + x] = rgb[3 * x] == 255 ? 0 : rgb[3 * x] + 1;
      }
    });
  return 0;
}

const bench_variant variants[] = {
    {"mandel-simd", BENCH_NO_ITERATIONS, supports, prepare, render, destroy}};
} // namespace

const bench_variant *bench_plugin(int *count) {
  *count = 1;
  return variants;
}
