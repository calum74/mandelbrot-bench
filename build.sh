#!/bin/sh
# Builds everything in ./build. Arguments are passed to cmake.
set -e
cd "$(dirname "$0")"

# Only fetch what's missing, to keep any other version that is checked out
missing=$(git submodule status | sed -n 's/^-[0-9a-f]* \([^ ]*\).*/\1/p')
if [ -n "$missing" ]; then
    # shellcheck disable=SC2086
    git submodule update --init --jobs 8 $missing
fi

# Some libraries need a recent version of Rust. This doesn't change the default
# toolchain. They are skipped if rustup isn't installed.
rust=1.95.0
if command -v rustup >/dev/null && ! rustup which --toolchain $rust cargo >/dev/null 2>&1; then
    rustup toolchain install $rust --profile minimal --no-self-update ||
        echo "Failed to install Rust $rust, so some libraries will be skipped"
fi

# Imagina needs clang
if [ ! -f build/CMakeCache.txt ] && [ -z "$CXX" ] && command -v clang++ >/dev/null; then
    export CC=clang CXX=clang++
fi
if [ ! -f build/CMakeCache.txt ] && command -v ninja >/dev/null; then
    export CMAKE_GENERATOR=Ninja
fi

cmake -S . -B build -DRUST_TOOLCHAIN=$rust "$@"
# With make, --parallel on its own doesn't limit the number of processes
cmake --build build --parallel "$(getconf _NPROCESSORS_ONLN)"
echo "Built build/mandelbrot-bench"
