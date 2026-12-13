# When can distant regions be separated?

## What a placement can read and change

![Around 18, the inner ring contains possible flips and the second ring can supply support.](images/influence-radius.svg)

A placement can change its own hole and adjacent enemy stones. Testing those enemies can read colours up to two steps from the placement. The second ring can supply support but keeps its colour on that move. [Capture examples](captures.md)

## When a stone contributes a constant

If an occupied hole is more than one step from **every** remaining empty hole, no future placement can flip it. Its contribution to first’s final margin is fixed at +1 for first or −1 for second. A fixed stone within two steps of an empty hole can still supply capture support, so its colour may still be needed to evaluate a move. [Permanence test](stability.md)

## A sufficient separation condition

Partition the empty holes into regions. If every pair of empties in different regions is at least **four steps apart**, one move’s changes (radius one) cannot reach any cell read by a move in another region (radius two). The condition continues to hold as holes fill. For assigned mover colours, local transitions in different regions can therefore be applied in either order.

## Why the scores still depend on turn order

![Only opposite corners 0 and 36 are empty. Second owns 1, 4 and 35. First owns all other stones.](images/independent-corners.svg)

Consider this constructed position with first to move. The two empty corners are six steps apart. Each line fills both holes, but the choice of where to spend first’s turn changes the score.

| First plays | Second plays | First’s captures | Second’s captures | Final stones (first–second) |
| --- | --- | --- | --- | --- |
| 0 | 36 | 1 and 4 | None | 35–2 |
| 36 | 0 | 35 | 5 | 33–4 |

Both lines were replayed with the board engine. Giving first the opening move in *both* regions would overstate what first can achieve. A solver using this separation would still need to choose a region on each global turn. The current [exact endgame search](../algorithms/endgame.md) searches the whole board.
