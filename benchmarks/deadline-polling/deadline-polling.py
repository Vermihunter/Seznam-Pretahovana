#!/usr/bin/env python3
"""Compare two classical alpha-beta implementations on one worker. Emit JSON on stdout."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
VARIANTS = ("baseline", "candidate")
FLAGS = ["-std=c++23", "-O3", "-DNDEBUG"]


def output(*args):
    return subprocess.check_output(args, text=True).strip()


def build(tmp, args):
    compiler = os.environ.get("CXX", "c++")
    source = HERE / "deadline_polling.cpp"
    versions = {}
    objects = []
    for name in VARIANTS:
        tree = getattr(args, name).resolve()
        include = tree / "include"
        obj = tmp / f"{name}.o"
        # Rename the whole engine namespace so inline and template symbols cannot coalesce.
        subprocess.run([compiler, *FLAGS, "-I", include, f"-Dpretahovana={name}_engine",
                        f"-DVARIANT={name}", "-c", source, "-o", obj], check=True)
        objects.append(obj)
        rev = subprocess.run(["git", "-C", tree, "rev-parse", "HEAD"], capture_output=True, text=True)
        header = include / "search/alphabeta/alpha_beta.hpp"
        if not header.exists():
            header = include / "core/alpha_beta.hpp"
        versions[name] = dict(revision=rev.stdout.strip() or None,
                              alpha_beta_sha256=hashlib.sha256(header.read_bytes()).hexdigest())
    binary = tmp / "compare"
    subprocess.run([compiler, *FLAGS, "-I", args.candidate / "include", source, *objects, "-o", binary], check=True)
    for name, interval in zip(VARIANTS, output(binary, "intervals").split()):
        versions[name]["interval_nodes"] = int(interval)
    clock_file = Path("/sys/devices/system/clocksource/clocksource0/current_clocksource")
    return binary, dict(compiler=output(compiler, "--version").splitlines()[0], cpu=cpu_model(),
                        system=platform.system(), kernel=platform.release(),
                        clocksource=clock_file.read_text().strip() if clock_file.is_file() else None,
                        flags=FLAGS, workers=1, variants=versions, max_depth=37, table_bytes=1048576,
                        evaluator={"material": 1, "vulnerability": 1})


def cpu_model():
    info = Path("/proc/cpuinfo")
    if info.exists():
        for line in info.read_text().splitlines():
            if line.startswith("model name"):
                return line.split(":", 1)[1].strip()
    return platform.processor() or platform.machine()


def positions(binary, args):
    fixture = json.loads((HERE.parent / "positions/v1/held-out.json").read_text())
    rows = []
    for game in fixture["games"][:args.positions]:
        for phase, pos in game["positions"].items():
            fixed_depth = {"opening": 7, "midgame": 8, "endgame": 6}[phase]
            trials = [("fixed", fixed_depth, 60000)] + [("timed", 37, b) for b in args.budgets_ms]
            for mode, depth, budget in trials:
                row = dict(seed=game["seed"], phase=phase, **pos, mode=mode, max_depth=depth, budget_ms=budget)
                for name in (VARIANTS if len(rows) % 2 == 0 else reversed(VARIANTS)):
                    result = output(binary, "position", name, pos["board"], pos["side"], str(depth), str(budget))
                    done, move, score, nodes, wall = result.split()
                    row[name] = dict(depth=int(done), move=int(move), score=None if score == "none" else int(score),
                                     nodes=int(nodes), wall_ms=float(wall), overshoot_ms=max(0, float(wall) - budget))
                if mode == "fixed":
                    a, b = row["baseline"], row["candidate"]
                    if a["depth"] != depth or any(a[k] != b[k] for k in ("depth", "move", "score", "nodes")):
                        raise ValueError(f"Fixed-depth oracle mismatch: {row}")
                rows.append(row)
    summary = []
    for mode, budget in dict.fromkeys((r["mode"], r["budget_ms"]) for r in rows):
        group = [r for r in rows if (r["mode"], r["budget_ms"]) == (mode, budget)]
        stats = dict(mode=mode, budget_ms=budget, positions=len(group))
        for name in VARIANTS:
            sample = [r[name] for r in group]
            stats[name] = dict(mean_depth=sum(r["depth"] for r in sample) / len(sample),
                               nodes=sum(r["nodes"] for r in sample), total_wall_ms=sum(r["wall_ms"] for r in sample),
                               max_deadline_overshoot_ms=max(r["overshoot_ms"] for r in sample))
            stats[name]["nodes_per_second"] = stats[name]["nodes"] * 1000 / stats[name]["total_wall_ms"]
        summary.append(stats)
    return dict(fixture="benchmarks/positions/v1/held-out.json", summary=summary, rows=rows)


def matches(binary, args):
    rows = []
    search_ms = args.game_ms - min(1, args.game_ms / 10)
    scores = {name: {s: dict(wins=0, stones=0, timeouts=0) for s in ("first", "second")} for name in VARIANTS}
    for seed in range(args.seed, args.seed + args.pairs):
        for seat in (("first", "second") if seed % 2 == 0 else ("second", "first")):
            result = output(binary, "game", str(seed), seat, str(args.game_ms))
            board, first, second, plies, timeout, peak_first, peak_second = result.split()
            overshoot = {"first": max(0, float(peak_first) - search_ms),
                         "second": max(0, float(peak_second) - search_ms)}
            stones = {"first": int(first), "second": int(second)}
            for side, other in (("first", "second"), ("second", "first")):
                stats = scores["candidate" if side == seat else "baseline"][side]
                stats["stones"] += stones[side]
                stats["wins"] += stones[side] > stones[other]
                stats["timeouts"] += timeout == side
            rows.append(dict(seed=seed, opening=board, candidate_seat=seat, awarded_stones=stones,
                             max_search_overshoot_ms=overshoot, accepted_moves=int(plies),
                             timeout_side=None if timeout == "none" else timeout))
            print(f"Finished game {len(rows)}/{2 * args.pairs} (seed {seed}, candidate {seat})", file=sys.stderr,
                  flush=True)
    return dict(hard_cap_ms=args.game_ms, search_budget_ms=search_ms,
                pairs=args.pairs, by_seat=scores, games=rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path, help="repository tree with per-node polling")
    parser.add_argument("candidate", type=Path, help="repository tree with batched polling")
    parser.add_argument("--positions", type=int, default=3, help="held-out games to sample (three positions each)")
    parser.add_argument("--budgets-ms", type=int, nargs="+", default=[5, 25, 100, 2950])
    parser.add_argument("--pairs", type=int, default=8)
    parser.add_argument("--seed", type=int, default=781000, help="first fresh paired-opening seed")
    parser.add_argument("--game-ms", type=int, default=2951, help="hard cap including player's return reserve")
    args = parser.parse_args()
    if not 0 <= args.positions <= 50 or args.pairs < 0 or args.game_ms <= 0 or min(args.budgets_ms) <= 0:
        parser.error("Use 0–50 fixture games, nonnegative pairs and positive time budgets")
    with tempfile.TemporaryDirectory() as work:
        binary, config = build(Path(work), args)
        report = dict(config=config, positions=positions(binary, args), matches=matches(binary, args))
    json.dump(report, sys.stdout, indent=2)
    print()


if __name__ == "__main__":
    main()
