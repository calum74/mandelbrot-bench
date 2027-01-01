# Uses vectors from Clang
if(NOT CONTRIB_imagina OR NOT CONTRIB_glm
        OR NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    return()
endif()
if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
    # For its __m256d functions
    find_library(LIBMVEC NAMES mvec libmvec.so.1)
    if(NOT LIBMVEC)
        return()
    endif()
    set(simd_libraries ${LIBMVEC})
    set(simd_options -mavx2 -mfma)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64" AND CONTRIB_simde)
    # Translates AVX2 to NEON, see compat/intrin.h
    set(simd_includes ${CONTRIB_simde})
else()
    return()
endif()
find_library(GMP gmp)
find_library(GMPXX gmpxx)
find_path(GMPXX_INCLUDE gmpxx.h)
if(NOT GMP OR NOT GMPXX OR NOT GMPXX_INCLUDE)
    return()
endif()

# Makes a copy of the sources, because a few lines are ambiguous using GMP instead
# of MPIR, or on macOS, and there is no other way to avoid it.
set(src ${CMAKE_CURRENT_BINARY_DIR}/src)
file(GLOB files ${CONTRIB_imagina}/*.cpp ${CONTRIB_imagina}/*.h)
file(COPY ${files} DESTINATION ${src})
execute_process(COMMAND sed -i.bak
    "s/return HPReal(x);/return HPReal((unsigned long)x);/" ${src}/Types.h
    COMMAND_ERROR_IS_FATAL ANY)
if(APPLE)
    # Here size_t and uint64_t are different types, so add a constructor for size_t
    execute_process(COMMAND sed -i.bak
        "s/^\\(.*\\)FExpDouble(const uint64_t\\(.*\\)$/&\\1FExpDouble(const size_t\\2/"
        ${src}/FloatExp.h
        COMMAND_ERROR_IS_FATAL ANY)
endif()

# Only the calculation. PixelManager.cpp is needed by a global variable.
set(sources ${src}/HInfLAEvaluator.cpp ${src}/FeatureFinder.cpp
    ${src}/Computation.cpp ${src}/Global.cpp ${src}/PixelManager.cpp)

add_shim(imagina shim.cpp ${sources})
set_target_properties(shim-imagina PROPERTIES CXX_STANDARD 20)
target_include_directories(shim-imagina SYSTEM PRIVATE compat ${src} ${CONTRIB_glm}
    ${simd_includes} ${GMPXX_INCLUDE})
target_link_libraries(shim-imagina PRIVATE ${GMPXX} ${GMP} ${simd_libraries})

# The same as its CMakeLists.txt
target_compile_options(shim-imagina PRIVATE
    ${simd_options} -fno-math-errno -fdeclspec -w)
set_source_files_properties(${src}/HInfLAEvaluator.cpp PROPERTIES
    COMPILE_OPTIONS "-fassociative-math;-ffp-contract=fast")
