# Development

- [Configure builds and run tests](../build.md)
- [Reproduce the memory-safety and concurrency checks](sanitizers.md)
- [Review the final clean builds and baseline comparison](final-verification.md)
- [Run compiler warnings and clang-tidy](static-analysis.md)
- [Run Cppcheck and review its remaining findings](cppcheck.md)
- [Generate the searchable C++ API reference](api.md)
- [Choose the owning CMake target](../architecture.md)
- [Pre-refactoring baseline](../refactoring-baseline.md)
- [Future development](../future-development.md)

## Format C++ sources

From the repository root, run `scripts/format.sh check` to report formatting differences or `scripts/format.sh apply` to fix them. Both commands use `clang-format-14` and the project’s [.clang-format](../../.clang-format).

[Documentation index](../README.md)
