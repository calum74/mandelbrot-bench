# add_rust_library(target dir)
# Builds the Rust crate in `dir`, whose library is called `target` and has the
# type "staticlib", and defines a CMake library to link to. Does nothing if the
# toolchain isn't installed, see build.sh.

set(RUST_TOOLCHAIN 1.95.0 CACHE STRING "The Rust toolchain, installed by rustup")

function(add_rust_library target dir)
    find_program(RUSTUP rustup HINTS $ENV{HOME}/.cargo/bin)
    if(NOT RUSTUP)
        return()
    endif()
    execute_process(COMMAND ${RUSTUP} which --toolchain ${RUST_TOOLCHAIN} cargo
        RESULT_VARIABLE error OUTPUT_QUIET ERROR_QUIET)
    if(error)
        return()
    endif()

    set(rustflags)
    if(BENCH_ARCH_FLAGS MATCHES "-march=native")
        set(rustflags -Ctarget-cpu=native)
    endif()

    # Always run cargo, because it knows which files have changed
    set(target_dir ${CMAKE_CURRENT_BINARY_DIR}/cargo)
    set(library ${target_dir}/release/lib${target}.a)
    add_custom_target(${target}-cargo
        COMMAND ${CMAKE_COMMAND} -E env RUSTFLAGS=${rustflags} ${ARGN}
            ${RUSTUP} run ${RUST_TOOLCHAIN} cargo build --release --locked --quiet
            --manifest-path ${dir}/Cargo.toml --target-dir ${target_dir}
        BYPRODUCTS ${library}
        COMMENT "Building Rust library ${target}"
        VERBATIM)
    add_library(${target} STATIC IMPORTED GLOBAL)
    set_target_properties(${target} PROPERTIES IMPORTED_LOCATION ${library})
    target_link_libraries(${target} INTERFACE m)
    add_dependencies(${target} ${target}-cargo)
endfunction()
