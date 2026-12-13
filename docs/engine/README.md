# Game engine

## Understand a position

- [Game rules and simultaneous captures](rules.md)
- [Bitboards, turn ownership and geometry](board-representation.md)
- [Numbered competition board](../board-analysis/README.md)

## Render a position

Render a 37-cell board string as a hexagon:

```sh
./build/app/render-board/render-board 'x....x.....oo....oo...........x...o..'
```

## Play one game

Play a reproducible local game with RandomPlayer first and GreedyPlayer second, then display the final board and stone counts:

```sh
./build/app/local-game/local-game
```

Local games are untimed by default. Pass a per-move budget as the fifth argument to `run_game` to give each turn a fresh deadline.
Players must check their deadline and return cooperatively. The runner waits for `choose_move` to return, so a player that never returns will stall the game. A late move ends the game before it changes the board or history. Use `awarded_stones(side)` for the result: the late player receives zero stones and the opponent keeps their current count.

## Schedule a tournament

Run an offline tournament from the project root and save the JSON report:

```sh
./build/app/tournament/tournament --player-a random --player-b greedy --games 10 --seed 42 --threads 2 --output results.json
```

[Inspect an MCTS tournament report](mcts-tournament-report.md)

[Documentation index](../README.md)
