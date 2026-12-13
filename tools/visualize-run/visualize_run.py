"""Generate a standalone JSON and SVG report from local game logs."""

import argparse
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from run_summary import summarize_run


def publish_report(report, output, match_summary):
    """Prepare all artifacts before replacing any existing report files."""
    from run_charts import write_charts

    output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output) as temporary:
        staging = Path(temporary)
        charts = write_charts(report, staging)
        summary = staging / "summary.json"
        summary.write_text(json.dumps(report, indent=2, allow_nan=False) + "\n", encoding="utf-8")
        files = [*charts, summary]

        # A supplied official summary may itself be named summary.json.
        for file in files:
            destination = output / file.name
            if destination.is_dir():
                raise ValueError(f"{file.name} is a directory in the output location")
            if match_summary and destination.exists() and destination.samefile(match_summary):
                raise ValueError("choose an output directory separate from the official summary")
        for file in files:
            file.replace(output / file.name)


def main():
    """Validate CLI arguments and report the evidence available for this run."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path, help="directory containing game-*.jsonl files")
    parser.add_argument("--output", type=Path, required=True, help="report output directory")
    parser.add_argument("--match-summary", type=Path, help="official final match JSON")
    args = parser.parse_args()
    try:
        report = summarize_run(args.logs, args.match_summary)
        if not report["logs"] and not args.match_summary:
            raise ValueError("no game-*.jsonl files found in the run directory")
        publish_report(report, args.output, args.match_summary)
    except ModuleNotFoundError as error:
        if error.name != "matplotlib":
            raise
        parser.exit(1, "Matplotlib is required. Install tools/visualize-run/requirements.txt.\n")
    except (OSError, ValueError) as error:
        parser.exit(1, f"Report generation failed: {error}\n")

    print(f'Created summary.json and five SVG charts. Score source: {report["source"]}.')
    if report["partial"]:
        print(f'Partial log evidence. Incomplete games: {report["incomplete"]}. '
              f'Issues: {len(report["issues"])}. See summary.json.', file=sys.stderr)


if __name__ == "__main__":
    main()
