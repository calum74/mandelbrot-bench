#pragma once
#include <span>
#include <string>

struct agreement {
  double in_set; // Proportion of pixels where both are, or are not, in the set
  double depth;  // The same, and also with about the same number of iterations
};

/*
  Compares two images. Libraries choose different escape radii, so one could
  always need more iterations than another. This is ignored.
*/
agreement compare(std::span<const float> image,
                  std::span<const float> reference);

// Writes a PGM file, where points in the set are black. Throws
// std::runtime_error on failure.
void write_image(const std::string &path, std::span<const float> image,
                 int width, int height);
