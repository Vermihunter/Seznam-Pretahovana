# Game rules

## Opening and legal moves

The competition board has 37 holes. The seeded opening plays four random legal placements, alternating first, second, first, second. First then chooses among the 33 remaining holes. On each turn the player places one stone in any empty hole. The turn passes to the opponent after every placement, including a capture. [Opening generator](../../include/core/game/opening.hpp) · [Numbered board](../board-analysis/README.md)

## Which stones flip?

Inspect each enemy stone directly adjacent to the new stone. It flips if it now has **at least three neighbours of the mover’s colour**, counting the new stone. Determine all flips using the same position, then apply them together. Distant stones keep their colour even when surrounded. [Board implementation](../../include/core/board/board.hpp)

## A capture that cannot chain

First owns holes **5 and 6**, second owns **11 and 12**, and first plays **18**. Hole 11 now touches all three friendly stones and flips. Hole 12 stays second’s colour: the newly flipped stone at 11 cannot contribute to another capture on this turn. [Numbered diagram](../board-analysis/images/hole-numbers.svg) · [Capture test](../../tests/captures_test.cpp)

## End of play

Play ends when the board is full. Each player counts their stones and the higher count wins. `Board::score(side)` is that side’s count minus the opponent’s. A tournament can also end a game early for a timeout or an illegal move. The runner records that outcome separately from the board score. [Local game runner](../../include/tournament/local_game.hpp) · [Board representation](board-representation.md)
