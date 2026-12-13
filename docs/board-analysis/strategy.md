# Threats and move order

## Recognize an immediate threat

An enemy stone can flip on the next move exactly when it touches an empty hole and already has at least two neighbours of the mover’s colour. The new placement supplies the third. [Vulnerability feature](../../include/evaluation/features/vulnerability.hpp)

![First owns 5, 6 and 7. Both enemy stones at 11 and 12 are vulnerable to a placement at 18.](images/capture-threat.svg)

First can play **18** to flip **11 and 12** together. Hole 11 has support at 5 and 6, while 12 has support at 6 and 7. That move gains three first-colour stones and removes two second-colour stones, a five-point swing in margin. Counting vulnerable stones alone cannot tell whether one move takes both. The multi-capture feature evaluates each legal placement. [Multi-capture feature](../../include/evaluation/features/multi_capture_threats.hpp)

## What the experiment measured

At depth three, adding vulnerability to material won **83 of 100 held-out games** against material alone across 50 openings played from both seats. This measures a particular evaluator, opponent and budget. [Ablation conditions and results](../../benchmarks/evaluation-ablation/README.md)

## Who controls an empty hole?

Both sides can legally take 18. Playing there first claims the hole and denies the opponent that placement. **Hypothesis:** an evaluator might value a shared capture opportunity differently depending on whose turn it is and what threats remain elsewhere. The example establishes the immediate gain only.

## Who gets the final move?

Each turn fills exactly one hole. With an odd number of empties the mover gets the final placement. With an even number the opponent does. After the four-move opening, first acts with 33 holes left and therefore moves last. Its final placement and captures cannot be answered. Whether that advantage wins depends on the position and the earlier choices. [Two-region tempo example](decomposition.md)
