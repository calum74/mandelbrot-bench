#pragma once
#include "bench_plugin.h"
#include <string>
#include <vector>

// Loads the shims, which are never unloaded. Warns about any that don't load.
// Sorted by name, but `mandelbrot` and its variants are first.
std::vector<const bench_variant *> load_plugins(const std::string &dir);
