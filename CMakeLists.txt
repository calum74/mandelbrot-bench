cmake_minimum_required(VERSION 3.21)

# Every library is built in the same way, so optimize by default
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type")
endif()

project(mandelbrot-bench LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

set(BENCH_ARCH_FLAGS "-march=native" CACHE STRING "Flags to select the CPU")
separate_arguments(arch_flags UNIX_COMMAND "${BENCH_ARCH_FLAGS}")
add_compile_options(${arch_flags})

find_package(Threads REQUIRED)

add_executable(mandelbrot-bench
    src/image.cpp
    src/main.cpp
    src/options.cpp
    src/plugins.cpp
    src/runner.cpp
    src/samples.cpp
    src/table.cpp)
target_include_directories(mandelbrot-bench PRIVATE include)
target_compile_definitions(mandelbrot-bench PRIVATE
    SAMPLES_DIR="${CMAKE_SOURCE_DIR}/samples")
target_compile_options(mandelbrot-bench PRIVATE -Wall -Wextra)
target_link_libraries(mandelbrot-bench PRIVATE ${CMAKE_DL_LIBS})

# add_shim(name sources...)
# Defines shim-<name>, which the driver loads from the plugins directory.
function(add_shim name)
    add_library(shim-${name} MODULE ${ARGN})
    target_include_directories(shim-${name} PRIVATE
        ${CMAKE_SOURCE_DIR}/include ${CMAKE_SOURCE_DIR}/shims/common)
    set_target_properties(shim-${name} PROPERTIES
        PREFIX "" OUTPUT_NAME ${name}
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/plugins)
    # Don't export anything from static libraries, and report undefined symbols
    # now instead of when loading it
    if(APPLE)
        # Undefined symbols are already an error
        target_link_options(shim-${name} PRIVATE -Wl,-exported_symbol,_bench_plugin)
    else()
        target_link_options(shim-${name} PRIVATE
            -Wl,--exclude-libs,ALL -Wl,--no-undefined -Wl,-Bsymbolic)
    endif()
    target_link_libraries(shim-${name} PRIVATE Threads::Threads)
endfunction()

include(shims/common/rust.cmake)

# Sets CONTRIB_<name> to the path of each submodule that is checked out
file(GLOB contribs ${CMAKE_SOURCE_DIR}/contrib/* ${CMAKE_SOURCE_DIR}/contrib/deps/*)
foreach(dir ${contribs})
    if(EXISTS ${dir}/.git)
        get_filename_component(name ${dir} NAME)
        set(CONTRIB_${name} ${dir})
    endif()
endforeach()

# Each directory describes how to build a library and its shim
file(GLOB shims CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/shims/*/CMakeLists.txt)
foreach(shim ${shims})
    get_filename_component(dir ${shim} DIRECTORY)
    get_filename_component(name ${dir} NAME)
    add_subdirectory(${dir})
    if(TARGET shim-${name})
        message(STATUS "Library ${name}: enabled")
    else()
        message(STATUS "Library ${name}: SKIPPED (missing submodule or requirement)")
    endif()
endforeach()

enable_testing()
add_subdirectory(tests)
