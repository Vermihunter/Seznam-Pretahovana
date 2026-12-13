# Přetahovaná

A C++23 project for Přetahovaná, a two-player game on a 37-hole hexagonal board. Run without arguments to print the game’s name, or pass a hole number to inspect its coordinates and neighbours.

The competition client transport requires libcurl 7.80 or later. On Ubuntu, install `libcurl4-openssl-dev` before configuring CMake.

Build and run from the project root:

```sh
cmake -S . -B build
cmake --build build
./build/app/pretahovana/pretahovana
./build/app/pretahovana/pretahovana 18
```

[Build and test](docs/build.md) · [Run a local game](docs/engine/README.md) · [Documentation index](docs/README.md)
