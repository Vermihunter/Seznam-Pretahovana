# Board geometry

## Read a hole number

Holes increase from 0 to 36 across rows of increasing axial coordinate `r`. Within a row, moving right increases `q` by one. Hole 18 is the origin. [Engine coordinate mapping](../../include/core/geometry/geometry.hpp)

![Each hole number above its axial coordinates, with 18 at (0, 0)](images/hex-coordinates.svg)

## Count the holes and neighbours

Ring `k` contributes `6k` holes around the centre. A board of radius `R` therefore has `1 + 3R(R + 1)` holes. At radius three the rings contain 6, 12 and 18 holes, plus the centre.

![Corner holes have three neighbours, non-corner edge holes have four and interior holes have six](images/neighbour-counts.svg)

The six corners and twelve other edge cells form the outer ring. The remaining nineteen cells have all six neighbours.

## Measure a distance

For a displacement `(Δq, Δr)`, the shortest path takes `max(|Δq|, |Δr|, |Δq + Δr|)` steps. From 18 at (0, 0) to 14 at (3, −1), the three magnitudes are 3, 1 and 2. A shortest route is 18 → 19 → 20 → 14.

![Three adjacent steps from the origin to hole 14](images/axial-distance.svg)

## Rotate or reflect a position

One clockwise sixth-turn maps `(q, r)` to `(−r, q + r)`. Reflection across `q = r` swaps the coordinates. Hole 13 at (2, −1) rotates to 26 at (1, 1) or reflects to 30 at (−1, 2). The origin stays fixed in both cases. [Engine symmetry maps](../../include/core/geometry/hex_symmetry.hpp)

![Hole 13 and its two labelled images around the fixed centre](images/symmetries.svg)

The six rotations, including the identity, and their six reflected counterparts preserve adjacency. Applying the same transformation to the board and the move therefore preserves which stones qualify for capture. [Capture mechanics](captures.md)
