"""Decode the events emitted by the remote game runner."""

import json
from dataclasses import dataclass, field

SIDES = ("first", "second")
OUTCOMES = ("won", "lost", "lost_on_time")


def integer(record, key, maximum=None, minimum=0):
    """Read an integer field without accepting booleans or out-of-range values."""
    value = record.get(key)
    if type(value) is not int or value < minimum or (maximum is not None and value > maximum):
        raise ValueError(f"invalid {key}")
    return value


def choice(record, key, allowed):
    """Read a protocol enum field."""
    value = record.get(key)
    if value not in allowed:
        raise ValueError(f"invalid {key}")
    return value


def mapping(record, key):
    """Require a nested JSON object before reading its fields."""
    value = record.get(key)
    if not isinstance(value, dict):
        raise ValueError(f"invalid {key}")
    return value


class MixedRunError(ValueError):
    """Signal that the observations cannot be combined into one run."""


@dataclass
class Game:
    """Keep the observations for one append-only game log."""

    starts: int = 0
    side: str | None = None
    level: int | None = None
    identity: dict = field(default_factory=dict)
    terminal: tuple | None = None
    ambiguous: bool = False
    moves: list = field(default_factory=list)
    errors: list = field(default_factory=list)

    def start(self, event):
        """Recognize resumed snapshots and reject changes to a game's identity."""
        side = choice(event, "you_are", SIDES)
        level = integer(event, "level", 14, 1)
        if self.starts and (side, level) != (self.side, self.level):
            self.ambiguous = True
            raise ValueError("conflicting seat or level")

        self.side, self.level = side, level
        self.starts += 1
        for key in ("git_commit", "player", "match_id"):
            if key not in event:
                continue
            value = event[key]
            if not isinstance(value, str) or not value:
                raise ValueError(f"invalid {key}")
            if key in self.identity and self.identity[key] != value:
                raise MixedRunError(f"mixed {key} in game")
            self.identity[key] = value

    def finish(self, event):
        """Compare terminal snapshots before applying the timeout scoring rule."""
        status = choice(event, "status", OUTCOMES)
        stones = mapping(event, "stones")
        snapshot = (status, integer(stones, "you", 37), integer(stones, "owl", 37), event["ply"])
        _, yours, opponent, ply = snapshot
        if yours + opponent != ply or (status != "lost_on_time" and ply != 37):
            raise ValueError("terminal stones disagree with ply")
        if status != "lost_on_time" and (status == "won") != (yours > opponent):
            raise ValueError("terminal stones disagree with status")
        if self.terminal and snapshot != self.terminal:
            self.ambiguous = True
            raise ValueError("conflicting terminal snapshots")
        self.terminal = snapshot

    def telemetry(self, event):
        """Keep measured values with their ply, omitting unavailable counters."""
        sample = {"ply": event["ply"]}
        integer(event, "hole", 36)
        if event["event"] == "turn_resolved":
            choice(event, "status", (*OUTCOMES, "playing"))
            integer(event, "result_ply", 37, event["ply"])
            fields = ("latency_us",)
        else:
            fields = ("search_us", "nodes_visited", "completed_depth", "cutoffs")
        for key in fields:
            if key in event:
                sample[key] = integer(event, key)

        if "mcts" in event:
            sample.update(mcts_counters(mapping(event, "mcts")))
        if sample.get("search_us") and "nodes_visited" in sample:
            sample["nodes_per_second"] = sample["nodes_visited"] * 1_000_000 / sample["search_us"]
        self.moves.append(sample)


def mcts_counters(mcts):
    """Extract optional tree and solver work without filling in missing measurements."""
    counters = {}
    for key in ("completed_simulations", "tree_nodes", "max_depth", "reused_nodes"):
        if key in mcts:
            counters[f"mcts_{key}"] = integer(mcts, key)

    if "endgame" in mcts:
        solver = mapping(mcts, "endgame")
        for key in ("nodes_visited", "completed_depth"):
            if key in solver:
                counters[f"mcts_endgame_{key}"] = integer(solver, key)
    return counters


def read_game(path):
    """Parse one game, retaining line numbers for diagnostics without exposing log content."""
    game = Game()
    expected = path.name[5:-6]
    with path.open("rb") as stream:
        for line_number, line in enumerate(stream, 1):
            try:
                event = json.loads(line)
                if not isinstance(event, dict) or not expected or event.get("game_id") != expected:
                    raise ValueError("game ID does not match file")
                integer(event, "timestamp_ms")
                kind = event.get("event")
                if kind == "submission_failed":
                    continue
                integer(event, "ply", 37)
                if kind == "game_started":
                    game.start(event)
                elif kind == "game_finished":
                    game.finish(event)
                elif kind in ("move_chosen", "turn_resolved"):
                    game.telemetry(event)
                else:
                    raise ValueError("unknown event")
            except (UnicodeDecodeError, json.JSONDecodeError):
                game.errors.append(f"line {line_number}: invalid JSON")
            except MixedRunError:
                raise
            except ValueError as error:
                game.errors.append(f"line {line_number}: {error}")
    return game
