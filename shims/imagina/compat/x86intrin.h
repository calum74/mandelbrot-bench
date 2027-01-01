// ArbitraryPrecision.h includes this directly
#pragma once
#ifdef __aarch64__
#include "intrin.h"
#else
#include_next <x86intrin.h>
#endif
