"""Reconcile local observations with the final match API or compete CLI output."""

import json

from game_log import OUTCOMES, SIDES, choice, integer, mapping


def side_score(summary, side):
    """Normalize the server's seat totals to the same units as log results."""
    seat = mapping(summary, side)
    games = integer(seat, "games")
    wins = integer(seat, "won", games)
    timeouts = integer(seat, "lost_on_time", games - wins)
    stones = integer(seat, "stones", 37 * (games - timeouts))
    return {
        "games": games, "wins": wins, "timeouts": timeouts, "losses": games - wins - timeouts,
        "stones": stones, "mean_stones": stones / games if games else None,
    }


def official_results(summary):
    """Check that the final counters agree before treating them as authoritative."""
    choice(summary, "status", ("finished",))
    counts = mapping(summary, "games")
    total = integer(counts, "total")
    issued = integer(counts, "issued", total)
    finished = integer(counts, "finished", issued)
    playing = integer(counts, "playing")
    sides = {side: side_score(summary, side) for side in SIDES}
    stones = integer(summary, "stones")
    if playing or finished != issued or sum(side["games"] for side in sides.values()) != finished:
        raise ValueError("inconsistent official game counts")
    if sum(side["stones"] for side in sides.values()) != stones:
        raise ValueError("inconsistent official stone totals")
    return {"scheduled": total, "finished": finished, "unissued": total - issued,
            "stones": stones, "by_side": sides}


def compare_list(entries, games, issues):
    """Compare final game membership, seats and awards when the API includes its list."""
    if not isinstance(entries, list):
        raise ValueError("invalid official list")
    seen = set()
    for entry in entries:
        if not isinstance(entry, dict):
            raise ValueError("invalid official game")
        key = entry.get("game")
        if not isinstance(key, str) or not key or key in seen:
            raise ValueError("invalid or duplicate official game ID")
        seen.add(key)
        side = choice(entry, "you_are", SIDES)
        status = choice(entry, "status", OUTCOMES)
        stones = integer(entry, "stones", 37)
        game = games.get(key)
        if game and game.terminal:
            logged, count, _, _ = game.terminal
            if (game.side, logged, 0 if logged == "lost_on_time" else count) != (side, status, stones):
                issues.append("official game result differs from log")
    if seen != games.keys():
        issues.append("official game list differs from discovered logs")
    return len(seen)


def reconcile(report, games, path):
    """Keep log evidence visible while selecting the official score for publication."""
    with path.open(encoding="utf-8") as stream:
        summary = json.load(stream)
    if not isinstance(summary, dict):
        raise ValueError("invalid official summary")
    match_id = summary.get("match_id", summary.get("id"))
    if not isinstance(match_id, str) or not match_id:
        raise ValueError("missing official match ID")
    if any(game.identity.get("match_id", match_id) != match_id for game in games.values()):
        raise ValueError("official summary belongs to a different match")

    official = official_results(summary)
    issues = report["issues"]
    if report["results"]["games"] != official["finished"]:
        issues.append("logged completion count differs from official count")
    if report["results"]["stones"] != official["stones"]:
        issues.append("logged stone total differs from official score")
    for side in SIDES:
        if official["by_side"][side] != report["by_side"][side]:
            issues.append(f"{side} seat results differ from official results")
    if "list" in summary and compare_list(summary["list"], games, issues) != official["finished"]:
        raise ValueError("official list length differs from finished count")

    report.update(source="official", official=official, total_stones=official["stones"],
                  partial=report["partial"] or bool(issues))
