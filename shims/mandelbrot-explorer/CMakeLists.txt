if(NOT CONTRIB_mandelbrot-explorer
        OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
    return()
endif()
find_library(GMP gmp)
# It needs OpenMP, which often isn't installed for Clang
find_program(GXX g++)
if(NOT GMP OR NOT GXX)
    return()
endif()
execute_process(COMMAND ${GXX} -print-file-name=libgomp.so
    OUTPUT_VARIABLE GOMP OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT EXISTS "${GOMP}")
    return()
endif()

# The same sources as its build_render.bat. Microsoft's compiler doesn't contract
# floating point operations by default, but GCC does.
set(src ${CONTRIB_mandelbrot-explorer}/src/engine)
set(objects)
foreach(file ${CMAKE_CURRENT_SOURCE_DIR}/shim.cpp ${src}/mandel_perturbation.cpp
        ${src}/float_math.cpp ${src}/interpolate.cpp)
    get_filename_component(name ${file} NAME_WE)
    set(object ${CMAKE_CURRENT_BINARY_DIR}/${name}.o)
    add_custom_command(OUTPUT ${object}
        COMMAND ${GXX} -std=c++17 -O3 ${arch_flags} -mavx2 -mfma -ffp-contract=off
            -fopenmp -fPIC -fvisibility=hidden -w "-D__stdcall="
            "-D__declspec(x)="
            -I${CMAKE_CURRENT_SOURCE_DIR}/compat -I${src} -I${CMAKE_SOURCE_DIR}/include
            -MMD -MF ${object}.d -MT ${object} -c ${file} -o ${object}
        DEPENDS ${file} ${CMAKE_CURRENT_SOURCE_DIR}/compat/intrin.h
        DEPFILE ${object}.d
        VERBATIM)
    list(APPEND objects ${object})
endforeach()

add_shim(mandelbrot-explorer ${objects})
set_target_properties(shim-mandelbrot-explorer PROPERTIES LINKER_LANGUAGE CXX)
target_link_libraries(shim-mandelbrot-explorer PRIVATE ${GMP} ${GOMP})
