# C++ API reference

## Follow a move through the engine

Start with `pretahovana::Board` for legal placements, simultaneous captures and scoring.
A runner calls `pretahovana::IPlayer::choose_move` with the board and a `pretahovana::SearchLimits` budget.
Alpha-beta asks `pretahovana::ILeafEvaluator` for a score from the side to move.
For remote play, `pretahovana::http::run_remote_games` coordinates workers and delivers completed games.

## Generate the searchable reference

With Doxygen installed, configure from the repository root and build the optional target.

```sh
cmake -S . -B build
cmake --build build --target docs
```

Open `build/api/html/index.html`. Use the search box for a symbol or the Files tab to browse headers and implementations. If you configure a different build directory, its `api/html/` directory holds the site. Classical builds work without Doxygen.
