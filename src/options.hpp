#pragma once
#include <string>
#include <vector>

struct options {
  std::vector<std::string> samples, libs; // Wildcards. Empty means everything
  int width = 800, height = 600;
  int depth = 0; // 0 to use the depth of each sample
  int repeats = 3;
  double timeout = 10; // Seconds, for each repeat
  int threads = 0;     // 0 to use them all
  bool check = false, csv = false, list = false;
  std::string dump;
  std::string samples_dir, plugins_dir;
};

// Exits if the options are invalid, or for --help
options parse_options(int argc, char **argv);

// Whether the name matches any of the patterns, or there are no patterns
bool matches(const std::string &name, const std::vector<std::string> &patterns);
