#!/bin/sh
# Builds everything in ./build. Arguments are passed to cmake.
set -e
cd "$(dirname "$0")"

# Only fetch what's missing, to keep any other version that is checked out
missing=$(git submodule status | sed -n 's/^-[0-9a-f]* \([^ ]*\).*/\1/p')
if [ -n "$missing" ]; then
    # shellcheck disable=SC2086
    git submodule update --init --depth 1 --jobs 8 $missing ||
        git submodule update --init --jobs 8 $missing
fi

# Imagina needs clang
if [ ! -f build/CMakeCache.txt ] && [ -z "$CXX" ] && command -v clang++ >/dev/null; then
    export CC=clang CXX=clang++
fi
if [ ! -f build/CMakeCache.txt ] && command -v ninja >/dev/null; then
    export CMAKE_GENERATOR=Ninja
fi

cmake -S . -B build "$@"
cmake --build build --parallel
echo "Built build/mandelbrot-bench"
