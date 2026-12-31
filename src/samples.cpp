#include "samples.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <regex>
#include <stdexcept>

namespace {
// Works for numbers which are too small for a double
double log10_of(const std::string &s) {
  const auto e = s.find_first_of("eE");
  const double exponent = e == s.npos ? 0 : std::stod(s.substr(e + 1));
  return std::log10(std::stod(s.substr(0, e))) + exponent;
}

sample read_sample(const std::filesystem::path &path) {
  sample s;
  s.name = path.stem();
  auto fail = [&](const std::string &message) {
    throw std::runtime_error(path.string() + ": " + message);
  };

  std::ifstream file(path);
  for (std::string line; std::getline(file, line);) {
    if (line.empty() || line[0] == '#')
      continue;
    static const std::regex format(R"(\s*(\w+)\s*=\s*(.*?)\s*)");
    std::smatch m;
    if (!std::regex_match(line, m, format))
      fail("expected 'key = value'");
    const std::string key = m[1], value = m[2];
    try {
      if (key == "title")
        s.title = value;
      else if (key == "re")
        s.re = value;
      else if (key == "im")
        s.im = value;
      else if (key == "radius")
        s.radius = value;
      else if (key == "depth")
        s.depth = std::stoi(value);
      else if (key == "power")
        s.power = std::stoi(value);
      else
        fail("unknown key " + key);
    } catch (const std::logic_error &) {
      fail("invalid value for " + key);
    }
  }

  static const std::regex number(R"(-?\d+(\.\d+)?([eE][-+]?\d+)?)");
  for (auto &n : {s.re, s.im, s.radius})
    if (!std::regex_match(n, number))
      fail("re, im and radius are required, and must be numbers");
  if (s.radius[0] == '-' || s.depth < 1 || s.power < 2)
    fail("radius, depth or power is out of range");
  s.log10_radius = log10_of(s.radius);
  if (!std::isfinite(s.log10_radius))
    fail("radius must not be 0");
  return s;
}
} // namespace

std::vector<sample> read_samples(const std::string &dir) {
  std::vector<sample> result;
  for (auto &entry : std::filesystem::directory_iterator(dir))
    if (entry.path().extension() == ".txt")
      result.push_back(read_sample(entry.path()));
  std::ranges::sort(result, [](const sample &a, const sample &b) {
    return std::tuple(a.power, -a.log10_radius, a.name) <
           std::tuple(b.power, -b.log10_radius, b.name);
  });
  return result;
}
