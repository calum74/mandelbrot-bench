if(NOT CONTRIB_mandelbrot)
    return()
endif()

# Skips its tests
add_subdirectory(${CONTRIB_mandelbrot}/src mandelbrot EXCLUDE_FROM_ALL)
set_target_properties(mandelbrot PROPERTIES CXX_STANDARD 23)
target_compile_options(mandelbrot PRIVATE -w)

add_shim(mandelbrot shim.cpp)
target_include_directories(shim-mandelbrot SYSTEM PRIVATE ${CONTRIB_mandelbrot}/include)
target_link_libraries(shim-mandelbrot PRIVATE mandelbrot)
