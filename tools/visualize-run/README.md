# Run-log parser

## Analyze a local run

From this directory, call the standard-library Python 3.10+ parser with the directory containing the client’s `game-*.jsonl` files. A parent directory is accepted when all discovered logs belong to one subdirectory.

```python
from run_summary import summarize_run

report = summarize_run("path/to/run")
# For a competition with a saved final server response:
report = summarize_run("path/to/run", match_summary="path/to/final-match.json")
```

## Read the results

`results`, `by_side`, `by_level` and `score_distribution` describe observed terminal games. Ordinary losses and timeouts are separate counts. A timeout awards zero stones. Repeated starts mark a game as resumed, and conflicting terminal snapshots exclude the game from scoring.

`total_stones` uses the official final score when supplied. The `official` section includes unissued games and server-side seat totals. `partial` flags missing or questionable log evidence, and `issues` explains discrepancies. Without a summary, `source` is `logs` and the scheduled quota is unknown.

## Interpret telemetry

`telemetry` and `by_ply` report sample counts, median, P95 and P99 with linear interpolation. Search and submission times are in microseconds. Node throughput uses turns with both a node count and positive search duration. Missing metrics are omitted.

The parser rejects multiple log directories and conflicting recorded player, revision or match identifiers. Historical logs can omit these fields. Keep each run in a separate directory when its identity cannot be verified from the events.

## Run the tests

```sh
python3 -m unittest discover -s tests -v
```

## Render the charts

With Matplotlib installed, pass the parser output to the headless SVG renderer. The same call accepts a summary loaded from JSON.

```python
from run_charts import write_charts

write_charts(report, "charts")
```

Open `overview.svg` for the score and seat comparison. The other four charts show the stone distribution, results by seat and difficulty, search measurements by ply, and submission latency. Official summaries supply the overview and seat totals when available. Distributions and timing charts use logged observations.
