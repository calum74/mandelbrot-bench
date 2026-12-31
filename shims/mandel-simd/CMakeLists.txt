if(NOT CONTRIB_mandel-simd OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
    return()
endif()

add_shim(mandel-simd shim.cpp ${CONTRIB_mandel-simd}/mandel_avx.c)
target_include_directories(shim-mandel-simd PRIVATE ${CONTRIB_mandel-simd})
# Its makefile uses -Ofast. OpenMP isn't used, see render().
set_source_files_properties(${CONTRIB_mandel-simd}/mandel_avx.c PROPERTIES
    COMPILE_OPTIONS "-mavx;-O3;-ffast-math;-w")
