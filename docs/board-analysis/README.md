# Board analysis

The competition board has 37 holes. Hole numbers start at zero and increase across each row. Hole 18 is the centre.

![Seven staggered rows numbered 0 through 36, with hole 18 highlighted](images/hole-numbers.svg)

## Explore the board

- [Geometry](geometry.md) — Read axial coordinates, count neighbours, measure distances and transform a position.
- [Captures](captures.md) — Follow one placement and see why two stones can flip together but captures cannot chain.

## Inspect a numbered hole

Inspect a hole with `./build/app/pretahovana/pretahovana 18`. To inspect a saved position, use the [board rendering example](../engine/README.md) and the [benchmark position fixtures](../../benchmarks/positions/README.md).

[Capture example on this board](../engine/rules.md#a-capture-that-cannot-chain) · [Board representation](../engine/board-representation.md)
