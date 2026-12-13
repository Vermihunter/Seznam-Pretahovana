# How many continuations are there?

## Count move histories

With `N` empty holes, every one is legal, and every move removes exactly one choice. Playing to a full board gives `N!` ordered continuations from a fixed position. With three empty holes there are six orders. Different orders can give the same coloured board or different flips. [Board rules](../../include/core/board/board.hpp)

## Count opening boards

The opening consists of four alternating placements. Neither player has three stones yet, so none can capture. There are **37 × 36 × 35 × 34 = 1,585,080** legal four-move histories. Swapping the order of either player’s two placements leaves the board unchanged. Dividing by **2! × 2!** gives **396,270 distinct labelled opening boards**, all with first to move and 33 holes empty.

Enumerating the legal four-ply tree with the board engine and deduplicating the two stone masks gives the same totals. This counts legal openings before symmetry reduction. The seed used by the random generator is a separate quantity. [Opening generator](../../include/core/game/opening.hpp)

## Bound the number of states

Each hole is empty, first or second, giving `3^37` possible colour assignments before legality checks. If either side can be specified to move, `2 × 3^37` bounds those board-and-turn combinations. Occupancy fixes the turn parity in a game starting with first. Neither bound counts the exact reachable states.

## Identify equivalent positions

Six rotations and six reflections preserve captures and scores when the side to move stays the same. A canonical key lets a solver reuse a result across equivalent boards. A symmetric board can have fewer than twelve distinct images, so dividing a raw count by twelve does not generally count equivalence classes. [Symmetry table](../../include/search/alphabeta/symmetry_transposition_table.hpp) · [Geometry examples](geometry.md)
