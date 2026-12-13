"""Summarize local game logs for competition and training reports."""

from collections import Counter, defaultdict
from pathlib import Path
from math import ceil, floor

from game_log import SIDES, read_game
from official_score import reconcile


def scores(outcomes):
    """Count ordinary losses and timeout losses separately using awarded stones."""
    counts = Counter(status for status, _ in outcomes)
    stones = sum(score for _, score in outcomes)
    return {
        "games": len(outcomes), "wins": counts["won"], "losses": counts["lost"],
        "timeouts": counts["lost_on_time"], "stones": stones,
        "mean_stones": stones / len(outcomes) if outcomes else None,
    }


def percentiles(values):
    """Interpolate quantiles linearly between adjacent ordered observations."""
    ordered = sorted(values)
    result = {"count": len(ordered)}
    for label, fraction in (("median", 0.5), ("p95", 0.95), ("p99", 0.99)):
        index = (len(ordered) - 1) * fraction
        low, high = ordered[floor(index)], ordered[ceil(index)]
        result[label] = low + (high - low) * (index - floor(index))
    return result


def metrics(samples):
    """Calculate each metric using only the turns that supplied it."""
    values = defaultdict(list)
    for sample in samples:
        for key, value in sample.items():
            if key != "ply":
                values[key].append(value)
    return {key: percentiles(series) for key, series in values.items()}


def load_run(directory):
    """Discover one run and reject observed configuration changes across files."""
    root = Path(directory)
    if not root.is_dir():
        raise ValueError("run directory does not exist")
    paths = sorted(root.rglob("game-*.jsonl"))
    if len({path.parent for path in paths}) > 1:
        raise ValueError("multiple log directories; select one run")

    games = {}
    observed = {}
    for path in paths:
        if path.is_symlink() or not path.is_file():
            raise ValueError("expected a regular game log file")
        game = read_game(path)
        for key, value in game.identity.items():
            if key in observed and observed[key] != value:
                raise ValueError(f"mixed {key}; select one configuration")
            observed[key] = value
        games[path.name[5:-6]] = game
    return games


def summarize_run(directory, match_summary=None):
    """Return a JSON-compatible summary without publishing game or match identifiers."""
    games = load_run(directory)
    outcomes = []
    sides = {side: [] for side in SIDES}
    levels = defaultdict(list)
    distribution = Counter()
    samples = []
    issues = []
    resumed = 0
    for index, game in enumerate(games.values(), 1):
        issues.extend(f"log {index}, {message}" for message in game.errors)
        if game.starts > 1:
            resumed += 1
        if not game.starts:
            issues.append(f"log {index}: missing game_started")
        if game.ambiguous:
            continue
        samples.extend(game.moves)
        if not game.terminal:
            continue

        status, stones, _, _ = game.terminal
        awarded = 0 if status == "lost_on_time" else stones
        outcome = (status, awarded)
        outcomes.append(outcome)
        distribution[awarded] += 1
        if game.side is not None:
            sides[game.side].append(outcome)
            levels[game.level].append(outcome)

    incomplete = len(games) - len(outcomes)
    report = {
        "source": "logs", "partial": bool(incomplete or issues or not games),
        "logs": len(games), "incomplete": incomplete, "resumed": resumed,
        "results": scores(outcomes), "by_side": {k: scores(v) for k, v in sides.items()},
        "by_level": {k: scores(v) for k, v in levels.items()},
        "score_distribution": dict(sorted(distribution.items())),
        "telemetry": metrics(samples), "by_ply": {}, "issues": issues,
        "total_stones": sum(value for _, value in outcomes) if outcomes else None,
    }
    by_ply = defaultdict(list)
    for sample in samples:
        by_ply[sample["ply"]].append(sample)
    report["by_ply"] = {ply: metrics(values) for ply, values in sorted(by_ply.items())}
    if match_summary is not None:
        reconcile(report, games, Path(match_summary))
    return report
