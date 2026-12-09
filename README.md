# Přetahovaná

A C++23 project for Přetahovaná, a two-player game on a 37-hole hexagonal board. Run without arguments to print the game’s name, or pass a hole number to inspect its coordinates and neighbours.

Build and run from the project root:

```sh
cmake -S . -B build
cmake --build build
./build/app/pretahovana/pretahovana
./build/app/pretahovana/pretahovana 18
```

Render a 37-cell board string as a hexagon:

```sh
./build/app/render-board/render-board 'x....x.....oo....oo...........x...o..'
```

Play a reproducible local game with RandomPlayer first and GreedyPlayer second, then display the final board and stone counts:

```sh
./build/app/local-game/local-game
```
