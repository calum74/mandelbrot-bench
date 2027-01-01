#pragma once

#if defined(__aarch64__)
// Defines the same types and functions, using NEON
#define SIMDE_ENABLE_NATIVE_ALIASES
#pragma push_macro("unused") // Imagina defines this
#undef unused
#include <simde/x86/avx2.h>
#include <simde/x86/fma.h>
#pragma pop_macro("unused")

// In SIMDe these need a constant. The compiler still simplifies them if it is one.
#undef _mm256_slli_epi64
#undef _mm256_srli_epi64
inline __m256i _mm256_slli_epi64(__m256i x, int n) {
  return _mm256_sllv_epi64(x, _mm256_set1_epi64x(n));
}
inline __m256i _mm256_srli_epi64(__m256i x, int n) {
  return _mm256_srlv_epi64(x, _mm256_set1_epi64x(n));
}
#else
#include <immintrin.h>
#include <x86intrin.h>

// These are part of the Microsoft compiler. The GNU C library has the same
// functions, with names defined by the x86-64 vector function ABI.
extern "C" {
__m256d _ZGVdN4v_log(__m256d);
__m256d _ZGVdN4v_log2(__m256d);
__m256d _ZGVdN4v_exp(__m256d);
}
#define _mm256_log_pd _ZGVdN4v_log
#define _mm256_log2_pd _ZGVdN4v_log2
#define _mm256_exp_pd _ZGVdN4v_exp
#endif

// In libc++ this only works for built-in types, and it also checks for infinity.
// Do the same as libstdc++. The constraint makes it the preferred overload.
#include <complex>
#ifdef _LIBCPP_VERSION
namespace std {
template <typename T>
  requires true
constexpr T norm(const complex<T> &c) {
  return c.real() * c.real() + c.imag() * c.imag();
}
} // namespace std
#endif
