#include "options.hpp"
#include "plugins.hpp"
#include "runner.hpp"
#include "samples.hpp"
#include "table.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <sched.h>
#include <unistd.h>

namespace {
std::string format(const char *f, auto... args) {
  char buffer[64];
  std::snprintf(buffer, sizeof buffer, f, args...);
  return buffer;
}

// Limits this process, and its children, to `threads` CPUs. Not every library has
// an option for this, but they all count the CPUs. Returns the number of CPUs.
int limit_threads(int threads) {
  cpu_set_t available;
  if (sched_getaffinity(0, sizeof available, &available))
    return 1;
  const int count = CPU_COUNT(&available);
  if (threads == 0 || threads == count)
    return count;
  if (threads > count) {
    std::cerr << "Warning: there are only " << count << " CPUs\n";
    return count;
  }
  cpu_set_t chosen;
  CPU_ZERO(&chosen);
  for (int cpu = 0, n = 0; cpu < CPU_SETSIZE && n < threads; ++cpu)
    if (CPU_ISSET(cpu, &available)) {
      CPU_SET(cpu, &chosen);
      ++n;
    }
  if (sched_setaffinity(0, sizeof chosen, &chosen)) {
    std::cerr << "Warning: cannot limit the number of CPUs\n";
    return count;
  }
  return threads;
}

// Correcting for a large overhead leaves mostly noise
bool too_noisy(const run_result &r) { return r.overhead > r.seconds; }

std::string describe(const run_result &r) {
  switch (r.status) {
  case run_result::ok:
    if (too_noisy(r))
      return "~";
    return format(r.seconds < 0.1 ? "%.1f" : "%.0f", r.seconds * 1000);
  case run_result::unsupported:
    return "-";
  case run_result::crashed:
    return "crash";
  case run_result::timed_out:
    return "timeout";
  case run_result::failed:
    break;
  }
  return "error";
}

// Reports patterns that don't match anything, which are probably mistakes
bool check_patterns(const std::vector<std::string> &patterns,
                    const std::vector<std::string> &names, const char *kind) {
  bool ok = true;
  for (auto &p : patterns)
    if (std::ranges::none_of(names,
                             [&](auto &name) { return matches(name, {p}); })) {
      std::cerr << "No " << kind << " matches '" << p << "', see --list\n";
      ok = false;
    }
  return ok;
}

int run_all(const options &opts) {
  const int threads = limit_threads(opts.threads);
  auto samples = read_samples(opts.samples_dir);
  auto libs = load_plugins(opts.plugins_dir);

  std::vector<std::string> sample_names, lib_names;
  for (auto &s : samples)
    sample_names.push_back(s.name);
  for (auto *l : libs)
    lib_names.push_back(l->name);
  const bool samples_ok = check_patterns(opts.samples, sample_names, "sample");
  const bool libs_ok = check_patterns(opts.libs, lib_names, "library");
  if (!samples_ok || !libs_ok)
    return 2;

  std::erase_if(samples, [&](auto &s) { return !matches(s.name, opts.samples); });
  std::erase_if(libs, [&](auto *l) { return !matches(l->name, opts.libs); });

  if (opts.list) {
    std::cout << "Libraries:\n";
    for (auto *l : libs)
      std::cout << "  " << l->name << "\n";
    std::cout << "\nSamples:\n";
    table t({"  name", "radius", "depth", "power"});
    for (auto &s : samples)
      t.add({"  " + s.name, s.radius, std::to_string(s.depth),
             std::to_string(s.power)});
    t.print();
    return 0;
  }
  if (libs.empty() || samples.empty()) {
    std::cerr << "Nothing to run\n";
    return 2;
  }

  const std::string resolution =
      std::to_string(opts.width) + "x" + std::to_string(opts.height);
  std::vector<std::string> header{"sample", "resolution", "depth", "radius"};
  for (auto *l : libs)
    header.push_back(l->name);
  table times(header);
  std::vector<double> overheads(libs.size());
  bool any_failed = false;

  shared_image image(std::size_t(opts.width) * opts.height);
  const bool progress = isatty(STDERR_FILENO);

  for (auto &s : samples) {
    const bench_view view{s.re.c_str(),
                          s.im.c_str(),
                          s.radius.c_str(),
                          s.log10_radius / std::log10(2.0),
                          opts.width,
                          opts.height,
                          opts.depth ? opts.depth : s.depth,
                          s.power,
                          threads};
    std::vector<std::string> row{s.name, resolution,
                                 std::to_string(view.max_iterations), s.radius};
    for (std::size_t i = 0; i < libs.size(); ++i) {
      if (progress)
        std::cerr << "\r\033[K" << s.name << ": " << libs[i]->name
                  << std::flush;
      const auto r =
          run(*libs[i], view, opts.repeats, opts.timeout, image.pixels());
      row.push_back(describe(r));
      if (r.status == run_result::ok)
        overheads[i] = std::max(overheads[i], r.overhead);
      any_failed |=
          r.status == run_result::failed || r.status == run_result::crashed;
    }
    times.add(row);
  }
  if (progress)
    std::cerr << "\r\033[K";

  if (opts.csv) {
    times.print_csv();
  } else {
    std::cout << "Milliseconds, using " << threads << " threads\n\n";
    times.print();
    for (std::size_t i = 0; i < libs.size(); ++i)
      if (overheads[i] > 0)
        std::cout << "\n* " << libs[i]->name << " runs a command. Up to "
                  << format("%.1f", overheads[i] * 1000)
                  << "ms of overhead was subtracted, and ~ means that this was "
                     "most of the time.\n";
  }
  return any_failed;
}
} // namespace

int main(int argc, char **argv) {
  try {
    return run_all(parse_options(argc, argv));
  } catch (const std::exception &e) {
    std::cerr << "mandelbrot-bench: " << e.what() << "\n";
    return 1;
  }
}
