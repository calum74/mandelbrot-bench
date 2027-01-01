#include "image.hpp"
#include "options.hpp"
#include "plugins.hpp"
#include "runner.hpp"
#include "samples.hpp"
#include "table.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <iostream>
#ifdef __APPLE__
#include <thread>
#else
#include <sched.h>
#endif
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
#ifdef __APPLE__
  // There is no way to choose the CPUs of a process
  const int count = std::max(1, int(std::thread::hardware_concurrency()));
  if (threads == 0 || threads == count)
    return count;
  if (threads > count) {
    std::cerr << "Warning: there are only " << count << " CPUs\n";
    return count;
  }
  std::cerr << "Warning: cannot limit the number of CPUs on macOS, so libraries "
               "without an\noption for the number of threads will use all "
            << count << "\n";
  return threads;
#else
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
#endif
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

  // Compare the images with this one, even if it wasn't selected
  const auto found = std::ranges::find(lib_names, "mandelbrot");
  const auto *reference_lib =
      found == lib_names.end() ? nullptr : libs[found - lib_names.begin()];
  if (opts.check && !reference_lib) {
    std::cerr << "--check needs the mandelbrot library\n";
    return 2;
  }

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
  table checks(header);
  for (std::size_t i = 0; i < libs.size(); ++i)
    if (libs[i]->flags & BENCH_COMMAND) {
      if (opts.csv)
        header.push_back(std::string(libs[i]->name) + " overhead");
      else
        header[4 + i] += " *";
    }
  table times(header);
  std::vector<double> overheads(libs.size());
  bool any_failed = false;

  if (!opts.dump.empty())
    std::filesystem::create_directories(opts.dump);

  const std::size_t size = std::size_t(opts.width) * opts.height;
  shared_image image(size), reference(opts.check ? size : 1);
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
    auto check_row = row;
    std::vector<std::string> overhead_cells;
    bool have_reference = false;
    if (opts.check)
      have_reference = run(*reference_lib, view, 1, opts.timeout,
                           reference.pixels())
                           .status == run_result::ok;

    for (std::size_t i = 0; i < libs.size(); ++i) {
      if (progress)
        std::cerr << "\r\033[K" << s.name << ": " << libs[i]->name
                  << std::flush;
      const auto r =
          run(*libs[i], view, opts.repeats, opts.timeout, image.pixels());
      row.push_back(describe(r));

      if (opts.csv && libs[i]->flags & BENCH_COMMAND)
        overhead_cells.push_back(r.status == run_result::ok
                                     ? format("%.1f", r.overhead * 1000)
                                     : "-");

      std::string check = "-";
      if (opts.check && have_reference && r.status == run_result::ok) {
        const auto a = compare(image.pixels(), reference.pixels());
        check = libs[i]->flags & BENCH_NO_ITERATIONS
                    ? format("%.2f", 100 * a.in_set)
                    : format("%.2f/%.2f", 100 * a.in_set, 100 * a.depth);
      }
      check_row.push_back(check);
      if (!opts.dump.empty() && r.status == run_result::ok)
        write_image(opts.dump + "/" + s.name + "-" + libs[i]->name + ".pgm",
                    image.pixels(), opts.width, opts.height);

      if (r.status == run_result::ok)
        overheads[i] = std::max(overheads[i], r.overhead);
      any_failed |=
          r.status == run_result::failed || r.status == run_result::crashed;
    }
    row.insert(row.end(), overhead_cells.begin(), overhead_cells.end());
    times.add(row);
    checks.add(check_row);
  }
  if (progress)
    std::cerr << "\r\033[K";

  if (opts.csv) {
    times.print_csv();
    if (opts.check) {
      std::cout << "\n";
      checks.print_csv();
    }
  } else {
    std::cout << "Milliseconds, using " << threads << " threads\n\n";
    times.print();
    for (std::size_t i = 0; i < libs.size(); ++i)
      if (overheads[i] > 0)
        std::cout << "\n* " << libs[i]->name << " runs a command. Up to "
                  << format("%.1f", overheads[i] * 1000)
                  << "ms of overhead was subtracted, and ~ means that this was "
                     "most of the time.\n";
    if (opts.check) {
      std::cout << "\nPercentage of pixels that agree with mandelbrot: whether "
                   "they are in the set / and\nthat they escape after the same "
                   "number of iterations\n\n";
      checks.print();
    }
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
