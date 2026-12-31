/*
  Fraktaler 3 moves each point by a random fraction of a pixel, and there isn't an
  option to disable this. So that every library calculates the same points, this
  is included before hybrid.cc and replaces the function.
*/
#pragma once
#define jitter fraktaler_jitter
#include "hybrid.h"
#undef jitter

inline void jitter(coord_t, coord_t, coord_t, coord_t, coord_t, coord_t,
                   double &x, double &y) noexcept {
  x = y = 0;
}
