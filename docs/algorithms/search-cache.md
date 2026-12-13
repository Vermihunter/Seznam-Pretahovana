# Transposition tables and move ordering

## When two paths reach the same position

A table entry stores the search depth, a score, the kind of bound and a best move. The key contains the mover’s stones, the opponent’s stones and the board size. The hash selects a slot. Lookup compares the full key before using it. [Position key](../../include/search/alphabeta/position_key.hpp) · [Table](../../include/search/alphabeta/transposition_table.hpp)

## What a cached score proves

The probe requires a legal cached move and a matching depth to reuse a score. A different-depth move can still guide ordering. [Cache probe](../../include/search/alphabeta/cached_search.hpp)

| Bound | What the caller can use |
| --- | --- |
| Lower | The score is at least this large. Cut off if the bound reaches beta. |
| Upper | The score is at most this large. Cut off if the bound is at or below alpha. |
| Exact | The value is known at this depth. For a hit inside the window, restore the full principal variation from exact entries or search again. |

## Which move comes first?

The legal table move goes first, then the previous iteration’s principal-variation move. At interior nodes, classical ordering tries larger captures first, then quiet moves that caused earlier cutoffs at this ply (killers), then other quiet moves ranked by history. The full-window root skips capture grouping and resolves exact ties in favour of the lower hole. An optional neural policy ranks the remaining moves after the two hints. [Classical ordering](../../include/search/alphabeta/classical_move_order.hpp) · [Neural ordering](neural-search.md)

## Reuse across turns

Ordinary iterative deepening shares entries across depths within one move. The remote vulnerability-reuse player also keeps entries between turns and resets them for a new game. In the eight-opening reuse comparison, the entire net gain came from the first four openings. [Per-game cache experiment](../../benchmarks/cache-reuse/README.md)
