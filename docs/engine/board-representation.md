# Board representation

## Two masks and a separate turn

`Board<Geometry>` stores two 64-bit masks, one per side. Bit `i` represents hole `i`. The masks must be disjoint and contain only playable bits. `Board::from_stones` checks both conditions. [Board](../../include/core/board/board.hpp) · [Bitboard type](../../include/core/board/bitboard.hpp)

The caller carries the turn as `Side::first` or `Side::second`. It passes that value to `play(side, move)`, which updates the board and returns the next side on success. An illegal placement returns `std::nullopt` and leaves both masks intact. A saved board string also needs a perspective: `x` means the supplied side, `o` its opponent and `.` an empty hole. [Side and move types](../../include/core/types.hpp) · [Board text](../../include/core/board/board_text.hpp)

## From a hole to its neighbours

`CompetitionGeometry` is `HexGeometry<3>`. Holes are numbered in increasing axial row `r`, then column `q`. For example, hole 18 is at `(0, 0)`. `neighbour_masks[18]` contains holes 11, 12, 17, 19, 24 and 25. Geometry computes these masks at compile time. [Geometry](../../include/core/geometry/geometry.hpp) · [Board analysis and diagram](../board-analysis/README.md)

## From masks to a move

| Question | Mask operation |
| --- | --- |
| Which holes are occupied? | Take the union of both stone masks. |
| Where can the player place a stone? | Intersect the complement of occupancy with `Geometry::valid_cell_mask` to exclude unused high bits. |
| Which enemies might flip? | Intersect the played hole’s neighbour mask with the enemy mask. |
| Which candidates qualify? | Count each candidate’s neighbours in the original friendly mask. Two or more qualify because the placement adds one. |

The engine collects qualifying bits before changing either colour. Callers that already selected a bit from `legal_moves()` can use `play_unchecked` to skip rechecking the hole. [Simultaneous capture example](rules.md#a-capture-that-cannot-chain)

## Size and trade-off

A single mask covers the 7, 19, 37 or 61 holes of radii 1 through 4. Radius 5 has 91 holes and would require a wider representation. A per-hole array is another way to express the same rules: the reference tests use one to check the bitboard results independently. [Reference engine tests](../../tests/reference_engine_test.cpp)
