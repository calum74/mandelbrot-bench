#pragma once
#include "bench_plugin.h"
#include <span>

struct run_result {
  enum status_type { ok, unsupported, failed, crashed, timed_out };
  status_type status = failed;
  double seconds = 0;  // The fastest, without the overhead
  double overhead = 0; // Already subtracted from `seconds`
  int repeats = 0;     // How many completed
};

/*
  Memory for an image, which is shared with child processes.
*/
class shared_image {
public:
  explicit shared_image(std::size_t size);
  ~shared_image();
  shared_image(const shared_image &) = delete;
  shared_image &operator=(const shared_image &) = delete;
  std::span<float> pixels() const { return {data, size}; }

private:
  float *data;
  std::size_t size;
};

/*
  Renders the view in a child process, so that we can stop it if it takes too
  long, and so that a crash or a memory leak doesn't affect anything else.
*/
run_result run(const bench_variant &, const bench_view &, int repeats,
               double timeout, std::span<float> image);
