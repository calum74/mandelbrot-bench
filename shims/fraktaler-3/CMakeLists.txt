find_package(PkgConfig)
if(PkgConfig_FOUND)
    pkg_check_modules(MPFR IMPORTED_TARGET mpfr gmp)
endif()
if(NOT CONTRIB_fraktaler-3 OR NOT CONTRIB_glm OR NOT CONTRIB_mpreal
        OR NOT CONTRIB_toml11 OR NOT MPFR_FOUND)
    return()
endif()

# Only the calculation, without its user interface, OpenCL or image formats
set(src ${CONTRIB_fraktaler-3}/src)
set(sources ${src}/bla.cc ${src}/engine.cc ${src}/hybrid.cc ${src}/param.cc
    ${src}/render.cc ${src}/wisdom.cc)
set_source_files_properties(${sources} PROPERTIES COMPILE_OPTIONS "-w")
set_source_files_properties(${src}/hybrid.cc PROPERTIES
    COMPILE_OPTIONS "-w;-include;${CMAKE_CURRENT_SOURCE_DIR}/no_jitter.hpp")
set_source_files_properties(${src}/param.cc PROPERTIES
    COMPILE_OPTIONS "-w;-include;${CMAKE_CURRENT_SOURCE_DIR}/no_exr.hpp")

add_shim(fraktaler-3 shim.cpp stubs.cpp ${sources})
target_include_directories(shim-fraktaler-3 SYSTEM PRIVATE ${src} ${CONTRIB_glm}
    ${CONTRIB_mpreal} ${CONTRIB_toml11}/include)
target_compile_definitions(shim-fraktaler-3 PRIVATE TOML11_API=4)
target_link_libraries(shim-fraktaler-3 PRIVATE PkgConfig::MPFR)
