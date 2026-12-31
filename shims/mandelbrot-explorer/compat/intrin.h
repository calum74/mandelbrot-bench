// The parts of Microsoft's compiler that Mandelbrot-Explorer needs
#pragma once
#include <cstdint>
#include <cstdio>
#include <x86intrin.h>

inline std::uint64_t _umul128(std::uint64_t a, std::uint64_t b,
                              std::uint64_t *high) {
  const auto product = static_cast<unsigned __int128>(a) * b;
  *high = product >> 64;
  return product;
}

// These have a different type of pointer on Linux
inline unsigned char _addcarry_u64(unsigned char carry, std::uint64_t a,
                                   std::uint64_t b, std::uint64_t *result) {
  return _addcarry_u64(carry, a, b,
                       reinterpret_cast<unsigned long long *>(result));
}

inline unsigned char _subborrow_u64(unsigned char borrow, std::uint64_t a,
                                    std::uint64_t b, std::uint64_t *result) {
  return _subborrow_u64(borrow, a, b,
                        reinterpret_cast<unsigned long long *>(result));
}

// Only used for profiling
inline int fopen_s(std::FILE **file, const char *name, const char *mode) {
  *file = std::fopen(name, mode);
  return !*file;
}
