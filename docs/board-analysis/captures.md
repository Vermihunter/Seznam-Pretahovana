# Which stones can a move flip?

## Where the rule looks

Place a stone in an empty hole. Only enemy stones touching that hole are candidates. For each candidate, count its neighbours of the mover’s colour, including the new stone. Three or more qualify it for capture. [Board implementation](../../include/core/board/board.hpp)

The move changes the placement hole and the qualifying candidates. The colours that decide those flips can be up to **two steps** from the placement, because a candidate has neighbours of its own.

## Why hole 12 stays put

First owns 5 and 6. Second owns 11 and 12. First places at 18. In the board excerpts below, blue marks first’s stones, gold marks second’s and green marks the planned placement.

![Before and after placing at 18, with 11 flipped and 12 unchanged](images/capture-neighbourhood.svg)

Hole 11 touches **5, 6 and 18**, so it flips. Hole 12 touches only **6 and 18** of first’s colour when captures are decided. Although 11 now belongs to first, the move ends without a second check.

## When two stones flip together

Give first one additional stone at **7** and repeat the placement. Hole 11 still qualifies. Hole 12 now touches **6, 7 and 18**, so it qualifies independently. The engine applies both flips together. [Capture rule tests](../../tests/captures_test.cpp)

![Before and after placing at 18 with support at 7, showing both 11 and 12 flipped](images/simultaneous-flips.svg)

[Coordinate map and neighbours](geometry.md) · [Game rules](../engine/rules.md)
