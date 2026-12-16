# Build and test

## Choose a preset

Run commands from the repository root with CMake 3.20 or newer, Make and a C++23 compiler. The presets use Unix Makefiles. Each writes to `build/presets/<name>/`. In guides that show `./build/app/…`, substitute your preset directory for `./build`.

| Preset | Use |
| --- | --- |
| `debug` | Classical engine and tests with debug symbols. |
| `release` | Optimized classical tools, tests and benchmarks. |
| `neural-debug`, `neural-release` | Corresponding builds with LibTorch tools and tests. |
| `asan` | Debug build with AddressSanitizer and UndefinedBehaviorSanitizer. |
| `tsan` | Separate debug build with ThreadSanitizer. |
| `analysis` | Debug build with `compile_commands.json` for clang-tidy. |

## Build and test the classical engine

The client requires libcurl 7.80 or newer. On Ubuntu install `libcurl4-openssl-dev`. The test suite also uses Node.js 22, jq and loopback HTTP fixtures. The first configure may download pinned dependencies. [Linux CI packages](../.github/workflows/ci.yml)

```sh
cmake --preset release
cmake --build --preset release --parallel 2
ctest --preset release
./build/presets/release/app/pretahovana/pretahovana 18
```

Omit the hole number to print the game’s name. Use the same preset name for configure, build and test. To see the available names, run `cmake --list-presets=all`.

## Optional replay viewer

The standard build and replay model have no GTK dependency. To build the window,
install gtkmm 3.24, pkg-config, a C compiler and glib-compile-resources. On Ubuntu
the development packages include `libgtkmm-3.0-dev` and `libglib2.0-dev-bin`.

```sh
cmake -S . -B build/viewer -DCMAKE_BUILD_TYPE=Release -DPRETAHOVANA_ENABLE_REPLAY_VIEWER=ON
cmake --build build/viewer --target replay-viewer
viewer="$PWD/build/viewer/app/replay-viewer/replay-viewer"
"$viewer"
```

The catalog groups saved competitions by match and training games by run and
player. Select a collection, filter by result or seat, and click a column heading
to sort. Totals describe the whole collection. Win rate uses completed games,
including timeouts. Double-click a replayable row or choose **Review game**.
**← Catalog** pauses playback and returns to the same selection and filters.

The viewer scans `CLIENT_LOG_DIR` at startup, falling back to `./logs` and then
a `logs` directory above the executable on Linux. For example, run
`CLIENT_LOG_DIR=/path/to/logs "$viewer"` to browse another archive.

- Competition summaries in `competition/<match>.json` and event logs in
  `competition/<match>/*.jsonl` provide results. A matching full game JSON
  in `competition/<match>/games/` enables replay by game ID.
- Training histories come from `owl-runs/<run>/<player>/<seat>/games/*.json`.
- **Result only** means the viewer could not reconstruct a full move history
  through the saved position. Local move choices alone cannot confirm a turn.

Use **Open…** or run `"$viewer" tests/fixtures/replay/training.json` to open a
game directly. Cancelling or selecting an invalid file keeps the previous game.

Use **Next** and **Previous** to step through individual placements, including
Owl replies. Move 0 is the opening. The centre label identifies the last player
and hole. Blue represents the first seat and gold the second.
A solid ring marks the stone just placed. Dashed rings mark stones flipped on
that move. The opening has no rings.

**Play** advances one placement per second by default and stops at the last
confirmed move. Set **Delay (ms)** between 100 and 10,000 before or during play.
Changing the delay starts a fresh interval from the current frame.
**Pause** keeps the displayed position. Stepping manually or opening the file
chooser also pauses playback. Press **Play** to resume from the displayed move.

The window, catalog, replay page and chooser use the `.ui` files under
`app/replay-viewer/`. Rebuild after editing them to refresh the embedded resources.
The executable can run from any directory.

## Instrument a debug build

The sanitizer presets instrument project targets and link the corresponding runtime into project executables. Use a GCC or GNU-style Clang toolchain with the sanitizer runtime available on your host.

```sh
cmake --preset asan
cmake --build --preset asan --parallel 2
ctest --preset asan -R '^CapturesTest'
```

For thread checks, select the compiler on the first configure of the `tsan` directory. On the verification host, the GCC 11 TSan runtime stopped at startup with `unexpected memory mapping`. The Clang 21 runtime ran the board-inspection tool successfully.

```sh
CXX=clang++-21 cmake --preset tsan
cmake --build --preset tsan --parallel 2
ctest --preset tsan -R '^TournamentTest\.Parallel'
```

For the tested compiler combinations, commands and results, see [sanitizer verification](development/sanitizers.md).

For the compilation database, use the [clang-tidy workflow](development/static-analysis.md).

## Optional neural build

The default build uses only the classical engine. For neural tools on Linux x86-64,
extract the pinned LibTorch 2.14.1 shared distribution outside the repository.
Use the [CPU archive](https://download.pytorch.org/libtorch/cpu/libtorch-shared-with-deps-2.14.1%2Bcpu.zip)
or the [CUDA 13.0 archive](https://download.pytorch.org/libtorch/cu130/libtorch-shared-with-deps-2.14.1%2Bcu130.zip).
Both use the C++11 libstdc++ ABI. Build with a compatible compiler and keep its
default `_GLIBCXX_USE_CXX11_ABI=1`. For CUDA, install the matching toolkit
and a compatible NVIDIA driver.

Set `CMAKE_PREFIX_PATH` to the extracted LibTorch directory for the configure command. Local overrides can also go in the ignored `CMakeUserPresets.json`.

```sh
CMAKE_PREFIX_PATH=/absolute/path/to/libtorch cmake --preset neural-release
cmake --build --preset neural-release --parallel 2
ctest --preset neural-release -R '^Neural'
./build/presets/neural-release/app/neural-check/neural-check --device auto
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
