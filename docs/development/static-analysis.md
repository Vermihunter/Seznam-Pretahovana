# Compiler warnings and clang-tidy

## Build with compiler warnings

The normal build enables `-Wall -Wextra -Wpedantic` for project C++ libraries, executables, tests and benchmarks on GCC and GNU-style Clang. Each target receives the flags privately. Dependency targets keep their own settings. MSVC and clang-cl warning profiles are outside this configuration.

## Analyse the configured targets

From the repository root, configure a Makefiles or Ninja build with a compilation database. Build once so generated fixture and revision headers exist. These commands use the default classical configuration.

```sh
cmake -S . -B build-analysis -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build-analysis --parallel 2
run-clang-tidy-21 -clang-tidy-binary clang-tidy-21 -p build-analysis -j 2 \
  "^$PWD/(app|benchmarks|src|tests)/"
```

For one file, use `clang-tidy-21 -p build-analysis src/protocol/json/move.cpp`. To include neural targets, enable the [LibTorch build](../build.md#optional-neural-build) in the analysis directory. The compilation database covers the targets enabled at configure time. Standalone benchmark drivers built outside CMake need their own compile commands.

## What to review

The [check list](../../.clang-tidy) looks for dangling handles, use after move, unsafe arithmetic, redundant copies and a small set of readability issues. Review fixes in context, especially in search loops. The runner limits input to project translation units. Header diagnostics from fetched dependencies and system headers are excluded.

## M8.4 verification

On Linux x86-64, GCC 11.4 built the Release configuration with CPU LibTorch. Clang 21.1.8 also built the classical board-inspection tool. The GPU predictor test requires CUDA hardware. LLVM 21.1.8 checked all 230 project translation units in the neural-enabled compilation database. The protocol decoders now copy six trivially copyable payloads directly. A targeted clang-tidy rerun of the three affected files reported no project diagnostics.

GCC still reports `-Wmissing-field-initializers` for partially specified aggregates, including CLI player settings, training options and protocol test fixtures. Omitted fields in those brace initializers receive their declared defaults or are value-initialized. The warning remains enabled so future changes are visible.
