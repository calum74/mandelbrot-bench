#include "options.hpp"

#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <fnmatch.h>
#include <iostream>
#include <sstream>
#ifdef __APPLE__
#include <climits>
#include <mach-o/dyld.h>
#endif

namespace {
const char usage[] =
    R"(Usage: mandelbrot-bench [options]

Compares the speed of Mandelbrot set renderers.

  --samples a,b*    Which samples (fractals) to render. Default: all
  --libs x,y*       Which libraries to run. Default: all
  --size WxH        Size of the image. Default: 800x600
  --depth N         Maximum number of iterations. Default: set by each sample
  --repeats N       Report the fastest of up to N renders. Default: 3
                    Stops early after 2 seconds.
  --timeout S       Give up on a render after S seconds. Default: 10
  --threads N       Number of threads (CPUs) to use. Default: all
  --check           Compare the images with those of `mandelbrot`
  --dump DIR        Write the images to DIR, in PGM format
  --csv             Output CSV instead of a table
  --list            List the samples and libraries
  --samples-dir DIR Where to find the samples
  --plugins-dir DIR Where to find the library shims
)";

[[noreturn]] void fail(const std::string &message) {
  std::cerr << "mandelbrot-bench: " << message << "\nTry --help\n";
  std::exit(2);
}

template <typename T>
T number(const std::string &option, std::string_view s, T min) {
  T value{};
  auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), value);
  if (error != std::errc{} || end != s.data() + s.size() || !(value >= min))
    fail("invalid value '" + std::string(s) + "' for " + option);
  return value;
}

std::filesystem::path executable_path() {
#ifdef __APPLE__
  char buffer[PATH_MAX];
  std::uint32_t size = sizeof buffer;
  if (_NSGetExecutablePath(buffer, &size))
    fail("the path of the executable is too long");
  return std::filesystem::canonical(buffer);
#else
  return std::filesystem::read_symlink("/proc/self/exe");
#endif
}

std::vector<std::string> split(const std::string &s) {
  std::vector<std::string> result;
  std::stringstream ss(s);
  for (std::string item; std::getline(ss, item, ',');)
    if (!item.empty())
      result.push_back(item);
  return result;
}
} // namespace

options parse_options(int argc, char **argv) {
  options o;
  o.samples_dir = SAMPLES_DIR;
  o.plugins_dir = executable_path().parent_path() / "plugins";

  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    auto value = [&]() -> std::string {
      if (++i >= argc)
        fail("missing value for " + arg);
      return argv[i];
    };
    if (arg == "--help" || arg == "-h") {
      std::cout << usage;
      std::exit(0);
    } else if (arg == "--samples")
      o.samples = split(value());
    else if (arg == "--libs")
      o.libs = split(value());
    else if (arg == "--size") {
      const auto s = value();
      const auto x = s.find('x');
      if (x == s.npos)
        fail("--size should look like 800x600");
      o.width = number(arg, s.substr(0, x), 1);
      o.height = number(arg, s.substr(x + 1), 1);
    } else if (arg == "--depth")
      o.depth = number(arg, value(), 1);
    else if (arg == "--repeats")
      o.repeats = number(arg, value(), 1);
    else if (arg == "--timeout")
      o.timeout = number(arg, value(), 0.001);
    else if (arg == "--threads")
      o.threads = number(arg, value(), 1);
    else if (arg == "--check")
      o.check = true;
    else if (arg == "--dump")
      o.dump = value();
    else if (arg == "--csv")
      o.csv = true;
    else if (arg == "--list")
      o.list = true;
    else if (arg == "--samples-dir")
      o.samples_dir = value();
    else if (arg == "--plugins-dir")
      o.plugins_dir = value();
    else
      fail("unknown option " + arg);
  }
  return o;
}

bool matches(const std::string &name,
             const std::vector<std::string> &patterns) {
  if (patterns.empty())
    return true;
  for (auto &p : patterns)
    if (fnmatch(p.c_str(), name.c_str(), FNM_CASEFOLD) == 0)
      return true;
  return false;
}
