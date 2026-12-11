# Benchmark positions v1

The two JSON files each contain 50 games on the 37-hole board. Use
`v1/tuning.json` (seeds 42–91) to compare candidates. Reserve
`v1/held-out.json` (seeds 7000–7049) for evaluating a selected candidate.
All three positions from a game belong to the same split.

Each game stores the legal hole indices in play order, starting with the first
player. Its opening was generated with `generate_opening(seed)`. Subsequent
moves were chosen by a fresh `RandomPlayer(seed)` shared between both sides.
The stored moves and boards define v1 across platforms.

| Position | Placements played (`ply`) | Empty holes | Next player (`side`) |
| --- | ---: | ---: | --- |
| opening | 4 | 33 | first |
| midgame | 16 | 21 | first |
| endgame | 31 | 6 | second |

Each `board` string is in hole-index order. `x` always belongs to the first
player, `o` to the second, and `.` is empty. Load it using
`decode_board(text, Side::first)`, then search from the recorded `side`.
Alternatively, replay the first `ply` entries of `moves` from an empty board.

Keep v1 fixed. Publish changes to the positions or split assignments as a new version.
