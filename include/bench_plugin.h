/*
  The interface between the benchmark driver and the shim for each library.

  A shim is a shared library which exports `bench_plugin`. Everything else in it
  should be hidden, since different libraries define the same names. See
  README.md for how to add one.
*/
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef struct bench_view {
  /* The centre and radius, in decimal, for example "-1.5" and "2.5e-100". The
     radius is the distance from the centre to the nearest edge of the image. */
  const char *re, *im, *radius;
  double log2_radius;
  int width, height;
  int max_iterations;
  int power; /* z -> z^power + c */
  int threads;
} bench_view;

typedef struct bench_timing {
  /* Set this if the library reports its own time. Otherwise it's negative, and
     the duration of render() is used. */
  double seconds;
  /* Time that was not spent rendering, and is subtracted from the above. For
     example the time needed to start a process. */
  double overhead;
} bench_timing;

enum {
  /* render() only knows if a point escaped, and not after how many iterations */
  BENCH_NO_ITERATIONS = 1,
  /* render() runs a command, see command.hpp */
  BENCH_COMMAND = 2
};

typedef struct bench_variant {
  const char *name;
  int flags;

  /* Whether the view can be rendered correctly */
  int (*supports)(const bench_view *);

  /* Does any work which should not be timed, such as parsing coordinates.
     The view outlives the result. Returns NULL on failure. */
  void *(*prepare)(const bench_view *);

  /* Renders the view, using view->threads threads. It's called several times, and
     must not reuse any results from last time. Writes the number of iterations
     of each point to `out`, in rows from the top (largest imaginary part), or 0
     if it didn't escape. Returns 0 on success. */
  int (*render)(void *state, float *out, bench_timing *timing);

  void (*destroy)(void *state);
} bench_variant;

/* Returns an array of `*count` variants */
typedef const bench_variant *(*bench_plugin_fn)(int *count);

#define BENCH_EXPORT __attribute__((visibility("default")))
BENCH_EXPORT const bench_variant *bench_plugin(int *count);

#ifdef __cplusplus
}
#endif
