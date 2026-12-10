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

Local games are untimed by default. Pass a per-move budget as the fifth argument to `run_game` to give each turn a fresh deadline. Players must check their deadline and return cooperatively. The runner waits for `choose_move` to return, so a player that never returns will stall the game. A late move ends the game before it changes the board or history. Use `awarded_stones(side)` for the result: the late player receives zero stones and the opponent keeps their current count.

Run an offline tournament from the project root and save the JSON report:

```sh
./build/app/tournament/tournament --player-a random --player-b greedy --games 10 --seed 42 --threads 2 --output results.json
```

Games come in pairs with swapped sides. Omit `--output` to print JSON to standard output. Add `--move-time-ms 100` for a 100 ms budget per move.

Start the local Drogon mock server and check it from another terminal:

```sh
./build/app/mock_server/mock_server --address 127.0.0.1 --port 8080
curl http://127.0.0.1:8080/health
```

The address and port above are the defaults. Port 0 selects an available port. Use Ctrl-C to stop the server. CMake uses an installed Drogon package or fetches Drogon on the first build. Running the server is offline.

Protected mock routes expect `Authorization: Bearer local-test-token`. Choose a different dummy token with `--test-token TOKEN`. The mock uses local credentials only. The public paths are `/`, `/health`, `/rules`, and `/openapi.json`.

Create a training game against the local opponent:

```sh
curl -s http://127.0.0.1:8080/games -H 'Authorization: Bearer local-test-token' -H 'Content-Type: application/json' -d '{"level":5,"side":"second"}'
```

Training levels range from 1 to 13. Select the local opponent at server startup with `--opponent greedy` (default) or `--opponent random`. The chosen strategy applies at every training level.
