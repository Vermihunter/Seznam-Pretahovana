# Build and test

## Build the classical tools

The competition client transport requires libcurl 7.80 or later. On Ubuntu, install `libcurl4-openssl-dev` before configuring CMake.

Build and run from the project root:

```sh
cmake -S . -B build
cmake --build build
./build/app/pretahovana/pretahovana
./build/app/pretahovana/pretahovana 18
```

## Run the tests

Run commands from the repository root. The full test suite uses Node.js 22, jq and loopback HTTP fixtures. The Linux workflow lists the packages installed on a clean runner. [Linux CI](../.github/workflows/ci.yml)

```sh
ctest --test-dir build --output-on-failure --no-tests=error
```

## Optional neural build

The default build uses only the classical engine. For neural tools on Linux x86-64,
extract the pinned LibTorch 2.14.1 shared distribution outside the repository.
Use the [CPU archive](https://download.pytorch.org/libtorch/cpu/libtorch-shared-with-deps-2.14.1%2Bcpu.zip)
or the [CUDA 13.0 archive](https://download.pytorch.org/libtorch/cu130/libtorch-shared-with-deps-2.14.1%2Bcu130.zip).
Both use the C++11 libstdc++ ABI. Build with a compatible compiler and keep its
default `_GLIBCXX_USE_CXX11_ABI=1`. For CUDA, install the matching toolkit
and a compatible NVIDIA driver.

```sh
cmake -S . -B build-neural -DPRETAHOVANA_ENABLE_NEURAL=ON -DBUILD_TESTING=ON \
  -DCMAKE_PREFIX_PATH=/absolute/path/to/libtorch
cmake --build build-neural --target neural-check neural_tests nn-benchmark nn-train nn-self-play nn-evaluate nn-reinforce generate-dataset neural-tournament neural-train neural-compete
ctest --test-dir build-neural -R '^Neural' --output-on-failure
./build-neural/app/neural-check/neural-check --device auto
```

## Check the selected device

`neural-check` creates a tensor and prints its device. By default, `auto`
uses CUDA when available and falls back to CPU. Use `--device cpu` to force CPU
or `--device cuda` to require a visible CUDA device. The check works offline.

Use the CPU archive for a CPU build. To check a CUDA installation, configure a separate build directory against the CUDA archive and run the device check there.

```sh
cmake -S . -B build-cuda -DPRETAHOVANA_ENABLE_NEURAL=ON -DCMAKE_PREFIX_PATH=/absolute/path/to/cuda-libtorch
cmake --build build-cuda --target neural-check
./build-cuda/app/neural-check/neural-check --device cuda
```

[Documentation index](README.md)
