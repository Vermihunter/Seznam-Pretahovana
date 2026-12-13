# Promote a candidate

## Set the decision thresholds

Set `options.promotion.minimum_pairs` and `options.promotion.minimum_mean_margin`
before starting the run. The defaults are 20 distinct paired openings and a
one-stone lead per game against the frozen champion. Both seats count equally.
The classical matches are retained as benchmarks. The run freezes the policy
in `run.json` so a restart uses the same thresholds.

| Champion match result | Decision | Next iteration starts from |
| --- | --- | --- |
| Fewer than the required pairs | Inconclusive | Current champion |
| Enough pairs, mean margin at or above the threshold | Accepted | Candidate |
| Enough pairs, mean margin at or below zero | Rejected | Current champion |
| Enough pairs, positive margin below threshold | Inconclusive | Current champion |

## Recover a pending decision

A failed, interrupted, incomplete, or mismatched tournament leaves the candidate
pending. Retry with the same checkpoint. A completed decision saves the full
tournament and the applied thresholds together in `iteration-N/evaluated.json`.
The run then publishes `champion.json` by atomic rename. Its `checkpoint` path
is relative to the run directory and its identity records the model ID and
payload checksum. If interrupted between writes, resume reconstructs the pointer
from the journal. Both checkpoints remain available after every outcome.

## Start the next iteration

Each iteration starts a fresh AdamW optimizer from the selected weights. Replay
keeps the generated games even after rejection. Self-play seeds advance with the
iteration, and training draws are seeded by the replay seed and iteration number.
Retrying an interrupted training phase repeats those draws. Resuming a published
candidate skips training altogether.

[Training index](README.md) · [Documentation index](../README.md)
