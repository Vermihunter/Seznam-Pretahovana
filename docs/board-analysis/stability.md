# When is a stone permanent?

A permanent stone keeps its colour in every legal continuation. A stone that survives the next move can still flip later.

## A sufficient test the evaluator uses

An occupied hole with **no empty neighbour** is permanent. Only an adjacent placement can flip it, and an occupied hole never becomes empty again. As the board fills, this test can certify additional stones. [Implemented permanence test](../../include/evaluation/features/stability.hpp)

## How permanence can propagate

![First owns 0 and 1. All neighbours of 1 are occupied. Hole 4 beside corner 0 remains empty.](images/stable-corner.svg)

Hole 1 is permanent because all four of its neighbours (0, 2, 5 and 6) are occupied. Corner 0 still touches empty hole 4, but it has only three neighbours in total. First permanently owns one of them, hole 1. Second can therefore occupy at most two of the three, even after placing at 4. Corner 0 is permanent too.

**Deduction.** A stone of degree `d` is permanent if at least `d − 2` of its neighbours are already proven permanent and friendly. That leaves at most two possible enemy neighbours. Newly proven stones can support the next deduction. The evaluator implements the no-empty-neighbour test only. [Capture threshold](captures.md)
