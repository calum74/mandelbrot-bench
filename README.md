# mandelbrot-bench

Compares the speed of open source Mandelbrot set renderers. They all render the same views, on the same CPU, and
are called directly from C++.

| Library | Algorithm |
| ------- | --------- |
| `mandelbrot` | [calum74/mandelbrot](https://github.com/calum74/mandelbrot), using an orbit tree |
| `mandelbrot-pixel` | The same library, calculating each pixel separately using bilinear approximation |
| `fraktaler-3` | [Fraktaler 3](https://fraktaler.mathr.co.uk) by Claude Heiland-Allen. Perturbation and bilinear approximation |
| `imagina` | [Imagina](https://github.com/5E-324/Imagina) by Zhuoran. Perturbation and multi-level linear approximation, using AVX2 |
| `fracst` | [fracst](https://github.com/alexcrisan1611/fracst) by Alex Crisan, in Rust. Perturbation and bilinear approximation, using AVX2 |
| `mandelbrot-explorer` | [Mandelbrot-Explorer](https://github.com/cbotx/Mandelbrot-Explorer) by cbotx. Perturbation, series approximation and bilinear approximation, using AVX2 |
| `rust-fractal` | [rust-fractal-core](https://github.com/rust-fractal/rust-fractal-core), in Rust. Perturbation and series approximation, but not bilinear approximation |
| `mandel-simd` | [mandel-simd](https://github.com/skeeto/mandel-simd) by Christopher Wellons. Simple iteration using AVX, in single precision so only for shallow views |

## Usage

```
./build.sh
build/mandelbrot-bench
build/mandelbrot-bench --samples 'deep*,flower' --libs mandelbrot,imagina --size 1920x1080 --depth 50000
```

This needs Linux or macOS, CMake, a C++23 compiler, GMP and MPFR (`libgmp-dev libmpfr-dev`, or `brew install cmake
gmp mpfr`). Clang is used if it's available, because `imagina` needs it. `mandelbrot-explorer` needs GCC, for OpenMP.
Libraries that can't be built are skipped. `mandelbrot-explorer` and `mandel-simd` need Linux on x86-64.

`fracst` and `rust-fractal` need [rustup](https://rustup.rs). `build.sh` installs the version of Rust that they need,
without changing the default version. The first build downloads their dependencies and takes a few minutes.

| Option | |
| ------ | --- |
| `--samples a,b*` | Which views to render. See `--list` |
| `--libs x,y*` | Which libraries to run |
| `--size WxH` | Size of the image (800x600) |
| `--depth N` | Maximum number of iterations. By default this is set by each sample |
| `--repeats N` | Report the fastest of up to N renders (3). There are fewer if they take more than 2 seconds |
| `--timeout S` | Give up on a render after S seconds (10) |
| `--threads N` | How many CPUs to use (all). On macOS, `fraktaler-3` ignores this |
| `--check` | Also report how many pixels agree with `mandelbrot` |
| `--dump DIR` | Write the images to a directory |
| `--csv` | Output CSV |

## Results

Milliseconds, using 8 threads of a virtual machine on an Intel Core i5-1240P, compiled using Clang 21. `-` means
that the library can't render the view, and `timeout` that it took more than 10 seconds (about 24 in this case).

```
sample          resolution   depth      radius  mandelbrot  mandelbrot-explorer  mandelbrot-pixel  fracst  fraktaler-3  imagina  mandel-simd  rust-fractal
----------------------------------------------------------------------------------------------------------------------------------------------------------
full               800x600    1000        1.25        14.8                  6.2              37.7    15.3          104     22.7          5.3           164
seahorse           800x600    3714    4.675e-4        22.7                 19.8               109    60.2          590     24.5          6.5           110
voyage             800x600  150032    4.135e-6         127                  129               653     311         3851      461            -          2113
flare              800x600     572    1.402e-9        12.8                  151              99.3    58.7          623     22.8            -          81.6
just-julia         800x600    9904   2.189e-13        64.9                  453              1284     565         4593      244            -           192
cartwheel          800x600   25138   7.827e-23         173                 1401              1772    1063         4400      392            -           426
flower             800x600   19984   9.495e-55        27.1                  278               648     310         1683      112            -          92.9
tick-tock          800x600   80000    8.3e-142         117                 1385              1106     642         1965      126            -           480
deep-e244          800x600  153320  5.375e-244        78.1                 1124               158    82.5          436     42.8            -          7023
cornflowers        800x600   21464  1.277e-732        25.0                  569               264     180         1873     59.3            -           112
magnum-opus-ex     800x600  400000    9.5e-944         282              timeout              1071    2104         3617      332            -          7000
cubic-julia        800x600   50767   9.517e-31         267                    -              1499       -         2033        -            -             -
```

Repeated runs differ by up to about 15%.

## What is measured

The time to calculate the number of iterations of every pixel, starting from nothing. This includes the reference
orbit and any tables, and nothing is reused from the previous repeat. It doesn't include parsing the coordinates, or
choosing colours (except in `mandel-simd`, where it can't be separated but is very fast).

Each library runs in its own process, one at a time.

Some differences between the libraries can't be avoided:

- `mandelbrot`, `fraktaler-3` and `imagina` also calculate derivatives, which are needed for slopes or distance
  estimates. The others don't.
- Fraktaler 3 supports many other formulas, so it isn't specialised for the Mandelbrot set.
- `imagina` is written for AVX2. On ARM this is translated to NEON by [SIMDe](https://github.com/simd-everywhere/simde),
  which needs two instructions for each of its vectors.

Settings that were changed from the defaults:

- `fraktaler-3` uses `double`, or `long double` for deep views. Until it has benchmarked itself, which takes minutes,
  it prefers `float` and `floatexp`. Here `float` isn't any faster but gets many pixels wrong, and `floatexp` is several
  times slower than `long double`. It doesn't use OpenCL. The random offset of each pixel is disabled, so that the
  images can be compared.
- `imagina` has its "high quality" option turned off, because this replaces some pixels with an average of random
  points nearby. It calculates iterations and not distance estimates.
- `mandelbrot-explorer` has its "periodic reference" turned off. By default, below 1e-280 it moves the reference to a
  minibrot, and stops using bilinear approximation if this is smaller than a pixel. That gives the same image but is
  over 10 times slower in `cornflowers` and `magnum-opus-ex`.
- `rust-fractal` uses the settings in its `default.toml`, except that it doesn't adjust the number of iterations.

### Accuracy

`--check` reports two percentages for each image: pixels which agree about being in the set, and pixels which also
have the same number of iterations to within 1. The constant difference due to each library's escape radius is
ignored.

All libraries agree on at least 99.9% of pixels about being in the set. Fewer pixels have the same number of
iterations in chaotic areas. A comparison with 600 pixels calculated in quadruple precision found these wrong by more
than 1 iteration:

| Sample | `mandelbrot` | `mandelbrot-pixel` | `fracst` | `mandelbrot-explorer` | `imagina` | `fraktaler-3` | `rust-fractal` |
| ------ | --- | --- | --- | --- | --- | --- | --- |
| flare | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| seahorse | 0 | 0 | 0 | 0 | 0 | 12 | 0 |
| just-julia | 1 | 4 | 3 | 5 | 24 | 41 | 144 |
| cartwheel | 2 | 2 | 3 | 2 | 24 | 50 | 149 |

The tolerance of the approximation in Fraktaler 3 is fixed in its source code. The errors in `rust-fractal` come from
its series approximation: without this, only 2 pixels are wrong in each of the last two samples, but `cartwheel` takes
7 times longer.

## Adding a sample

Add a file to `samples`. The radius is the distance from the centre to the nearest edge of the image.

```
title = Flare
re = -1.942476359372
im = 0.000000103083
radius = 1.402e-9
depth = 572
power = 2
```

## Adding a library

1. Add it as a submodule: `git submodule add <url> contrib/<name>`
2. Write `shims/<name>/shim.cpp`, which implements [bench_plugin.h](include/bench_plugin.h). A shim can have several
   variants, for different algorithms or options. `shims/mandelbrot` is a good example.
3. Write `shims/<name>/CMakeLists.txt`. This calls `add_shim(<name> shim.cpp ...)` with whichever source files of the
   library are needed, or returns if something is missing. `CONTRIB_<name>` is the path of the submodule.
4. Run it using `--check` and `--dump`, to make sure that it renders the correct view.

Each shim is a separate plugin with hidden symbols, so libraries can't interfere with each other.

If a program can only be used from the command line, then the shim can run it using
[command.hpp](shims/common/command.hpp), and set the `BENCH_COMMAND` flag. If the program doesn't report its own
timings, then the overhead of starting it and writing the image is measured using a trivial view, and subtracted.
These libraries are marked with `*`, and `~` means that most of the time was overhead so the result isn't
meaningful. None of the current libraries need this.

To test the driver: `ctest --test-dir build`

## Libraries that aren't included

- These need a GPU: FractalShark, mandelbloom, GAPFixFractal, corgi, fract, BROT, and viewers using WebGL or WebGPU.
- These can't render the samples: Divetoxx/Mandelbrot has a fixed size, depth and precision, antorsae/mandelbrot is
  limited to double-double precision, and momolog/fractal is a viewer for macOS.
- DeepDrill, Meter Mandelbrot and MandelbrotPerturbation use series approximation, like `rust-fractal`.
  ImaginaFractal/Algorithms contains examples for an unfinished framework.
- These are hard to compare fairly: Fractalshades is compiled while it runs, Fractal Zoomer is a Java application, and
  Kalles Fraktaler is for Windows and has been replaced by Fraktaler 3.

## Licences

The submodules have their own licences. In particular Fraktaler 3 and Imagina use the AGPL, and rust-fractal uses the
GPL, so take care when distributing the compiled plugins.
