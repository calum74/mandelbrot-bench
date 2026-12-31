if(NOT CONTRIB_rust-fractal)
    return()
endif()
# It builds its own GMP, MPFR and MPC, which don't compile as C23
add_rust_library(rust_fractal_shim ${CMAKE_CURRENT_SOURCE_DIR} CFLAGS=-std=gnu17)
if(NOT TARGET rust_fractal_shim)
    return()
endif()

add_shim(rust-fractal shim.cpp)
target_link_libraries(shim-rust-fractal PRIVATE rust_fractal_shim)
