#pragma once
#include <string>
#include <vector>

struct sample {
  std::string name, title;
  std::string re, im, radius;
  double log10_radius = 0;
  int depth = 0;
  int power = 2;
};

// Reads all of the files in a directory. The shallowest are first. Throws
// std::runtime_error if any are invalid.
std::vector<sample> read_samples(const std::string &dir);
