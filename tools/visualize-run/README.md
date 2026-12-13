# Visualize a run

Generate a JSON summary and five SVG charts from a local run. The tool uses Python 3.10+ and Matplotlib. Run the following commands from the repository root.

## Install

```sh
python3 -m pip install -r tools/visualize-run/requirements.txt
```

## Training logs

Point the CLI at a single training run. The report groups completed games by seat and difficulty level.

```sh
python3 tools/visualize-run/visualize_run.py logs/my-training-run --output reports/training
```

## Competition logs

Supply the final server response when available. Omit `--match-summary` to report the score recorded by the client.

```sh
python3 tools/visualize-run/visualize_run.py logs/my-match --output reports/match \
  --match-summary path/to/final-match.json
```

## Read the report

Open `overview.svg` for the score and seat comparison. The other charts cover stone distribution, results by seat and level, search performance, and submission latency.

In `summary.json`, `source` identifies where `total_stones` came from. An official summary supplies the scheduled quota and authoritative score. The log-derived `results` count ordinary losses and timeouts separately. Timeouts award zero stones. Conflicting terminal snapshots are excluded from scoring.

Partial evidence produces a report and a warning. Inspect `incomplete` and `issues` before publishing. Missing measurements are omitted from telemetry percentiles. Use a separate input directory per run, especially for historical logs that omit player and revision identifiers.

## Offline smoke test

Run against the bundled synthetic fixtures from a fresh checkout. They include incomplete and malformed records, so a partial-evidence warning is expected.

```sh
python3 tools/visualize-run/visualize_run.py tools/visualize-run/tests/fixtures --output build/visualize-smoke
python3 -m unittest discover -s tools/visualize-run/tests -v
```
