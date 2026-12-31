#pragma once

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
