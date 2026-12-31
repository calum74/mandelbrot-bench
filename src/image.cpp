#include "image.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <vector>

agreement compare(std::span<const float> image,
                  std::span<const float> reference) {
  std::size_t same_set = 0, same_depth = 0;
  std::vector<float> differences;
  for (std::size_t i = 0; i < image.size(); ++i) {
    const bool escaped = image[i] > 0;
    if (escaped != (reference[i] > 0))
      continue;
    ++same_set;
    if (escaped)
      differences.push_back(image[i] - reference[i]);
    else
      ++same_depth;
  }
  if (!differences.empty()) {
    auto middle = differences.begin() + differences.size() / 2;
    std::ranges::nth_element(differences, middle);
    const float offset = *middle;
    same_depth += std::ranges::count_if(
        differences, [&](float d) { return std::abs(d - offset) <= 1.01f; });
  }
  const double size = double(image.size());
  return {same_set / size, same_depth / size};
}

void write_image(const std::string &path, std::span<const float> image,
                 int width, int height) {
  // Equalize the histogram, because depths can be in a very narrow range
  std::vector<float> sorted;
  for (float v : image)
    if (v > 0)
      sorted.push_back(v);
  std::ranges::sort(sorted);

  std::vector<char> pixels(image.size());
  for (std::size_t i = 0; i < image.size(); ++i)
    if (image[i] > 0) {
      const auto rank =
          std::ranges::lower_bound(sorted, image[i]) - sorted.begin();
      pixels[i] = char(40 + 215 * rank / sorted.size());
    }

  std::ofstream file(path, std::ios::binary);
  file << "P5\n" << width << " " << height << "\n255\n";
  file.write(pixels.data(), std::streamsize(pixels.size()));
  file.close();
  if (!file)
    throw std::runtime_error("cannot write " + path);
}
