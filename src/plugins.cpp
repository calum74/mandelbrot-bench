#include "plugins.hpp"

#include <algorithm>
#include <dlfcn.h>
#include <filesystem>
#include <iostream>
#include <string_view>

std::vector<const bench_variant *> load_plugins(const std::string &dir) {
  std::vector<const bench_variant *> result;
  std::error_code error;
  for (auto &entry : std::filesystem::directory_iterator(dir, error)) {
    if (entry.path().extension() != ".so")
      continue;
    // Local, because the libraries define the same names
    void *lib = dlopen(entry.path().c_str(), RTLD_NOW | RTLD_LOCAL);
    auto fn = lib ? bench_plugin_fn(dlsym(lib, "bench_plugin")) : nullptr;
    if (!fn) {
      std::cerr << "Warning: cannot load " << dlerror() << "\n";
      continue;
    }
    int count = 0;
    const auto *variants = fn(&count);
    for (int i = 0; i < count; ++i)
      result.push_back(variants + i);
  }
  std::ranges::sort(result, {}, [](const bench_variant *v) {
    const std::string_view name = v->name;
    return std::pair(!name.starts_with("mandelbrot"), name);
  });
  return result;
}
