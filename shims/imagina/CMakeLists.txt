# Uses vectors from Clang, and __m256d functions from libmvec
if(NOT CONTRIB_imagina OR NOT CONTRIB_glm
        OR NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang"
        OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
    return()
endif()
find_library(LIBMVEC NAMES mvec libmvec.so.1)
find_library(GMP gmp)
find_library(GMPXX gmpxx)
if(NOT LIBMVEC OR NOT GMP OR NOT GMPXX)
    return()
endif()

# Makes a copy of the sources, because one line is ambiguous using GMP instead of
# MPIR, and there is no other way to avoid it.
set(src ${CMAKE_CURRENT_BINARY_DIR}/src)
file(GLOB files ${CONTRIB_imagina}/*.cpp ${CONTRIB_imagina}/*.h)
file(COPY ${files} DESTINATION ${src})
execute_process(COMMAND sed -i
    "s/return HPReal(x);/return HPReal((unsigned long)x);/" ${src}/Types.h
    COMMAND_ERROR_IS_FATAL ANY)

# Only the calculation. PixelManager.cpp is needed by a global variable.
set(sources ${src}/HInfLAEvaluator.cpp ${src}/FeatureFinder.cpp
    ${src}/Computation.cpp ${src}/Global.cpp ${src}/PixelManager.cpp)

add_shim(imagina shim.cpp ${sources})
set_target_properties(shim-imagina PROPERTIES CXX_STANDARD 20)
target_include_directories(shim-imagina SYSTEM PRIVATE compat ${src} ${CONTRIB_glm})
target_link_libraries(shim-imagina PRIVATE ${GMPXX} ${GMP} ${LIBMVEC})

# The same as its CMakeLists.txt
target_compile_options(shim-imagina PRIVATE
    -mavx2 -mfma -fno-math-errno -fdeclspec -w)
set_source_files_properties(${src}/HInfLAEvaluator.cpp PROPERTIES
    COMPILE_OPTIONS "-fassociative-math;-ffp-contract=fast")
