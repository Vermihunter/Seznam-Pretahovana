#!/usr/bin/env python3
"""Play local tournaments, train against the Owl, or enter an official competition."""
import argparse
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile
from datetime import datetime, timezone
from pathlib import Path
from urllib.error import HTTPError, URLError
from urllib.parse import quote, urlsplit
from urllib.request import HTTPRedirectHandler, Request, build_opener

ROOT = Path(__file__).resolve().parents[1]
OFFICIAL = "https://pretahovana.prcek.io"


def save(path, data):
    tmp = path.with_suffix(".tmp")
    tmp.write_text(json.dumps(data, indent=2) + "\n")
    tmp.replace(path)


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None


def read_client_env(path):
    """Read single-line CLIENT_* assignments as data, including quoted values."""
    settings = {}
    for number, line in enumerate(path.read_text(encoding="utf-8-sig").splitlines(), 1):
        line = re.sub(r"^export\s+", "", line.strip())
        if not line.startswith("CLIENT_"):
            continue
        key, equals, value = line.partition("=")
        key = key.strip()
        if not equals or not re.fullmatch(r"CLIENT_[A-Za-z0-9_]+", key):
            raise ValueError(f"{path}:{number}: invalid client setting")
        value = value.strip()
        if value.startswith(("'", '"')):
            try:
                value, = shlex.split(value, comments=True)
            except ValueError:
                raise ValueError(f"{path}:{number}: invalid quoted value for {key}") from None
        else:
            value = re.split(r"\s+#", value, maxsplit=1)[0].rstrip()
        settings[key] = value
    return settings


class Server:
    def __init__(self, base_url=None, env_file=None):
        self.client_env = read_client_env(env_file) if env_file is not None else {}
        settings = os.environ if env_file is None else self.client_env
        self.url = (base_url or settings.get("CLIENT_BASE_URL") or OFFICIAL).rstrip("/")
        url = urlsplit(self.url)
        if url.scheme not in ("http", "https") or not url.hostname or url.username or url.password or url.query or url.fragment:
            raise ValueError("Expected an HTTP(S) server URL without credentials, query, or fragment")
        self.token = settings.get("CLIENT_TOKEN")
        if env_file is not None and not self.token:
            raise ValueError(f"{env_file}: missing CLIENT_TOKEN")
        if env_file is None and not self.token and self.url == OFFICIAL:
            common = subprocess.check_output(
                ["git", "-C", str(ROOT), "rev-parse", "--path-format=absolute", "--git-common-dir"],
                text=True).strip()
            config = Path(common).parent / ".env.client.official"
            if config.is_file():
                self.token = subprocess.check_output(
                    ["bash", "-c", 'source "$1" >/dev/null && printf %s "${CLIENT_TOKEN:-}"',
                     "owl-server", str(config)], text=True)
        if not self.token:
            raise ValueError("Set CLIENT_TOKEN, or use the official server with .env.client.official")
        self.http = build_opener(NoRedirect())

    def get(self, path):
        req = Request(self.url + path, headers={"Authorization": "Bearer " + self.token,
                                                 "Accept": "application/json"})
        with self.http.open(req, timeout=20) as response:
            return json.load(response)

    def quota(self):
        account = self.get("/me")
        def budget(used, limit):
            u, n = account[used], account[limit]
            if any(type(v) is not int or v < 0 for v in (u, n)):
                raise ValueError("Invalid /me allowance")
            return {"used": u, "limit": n, "remaining": max(0, n-u)}
        return {"training_games": budget("games", "max_games"),
                "competition_matches": budget("matches", "max_matches")}


def load_players(path, selection, executable="train"):
    roster = json.loads(path.read_text())["players"]
    if not isinstance(roster, dict) or not roster:
        raise ValueError("Expected a nonempty players object in the config")
    names = list(roster) if selection is None else selection
    if len(set(names)) != len(names):
        raise ValueError("Duplicate player in --players")
    players = []
    for name in names:
        if name not in roster or not re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9_.-]*", name):
            raise ValueError(f"Unknown or invalid player name: {name}")
        spec = roster[name]
        if not isinstance(spec, dict) or not isinstance(spec.get("player"), str) or not spec["player"]:
            raise ValueError(f"{name}: expected a player selector")
        if not isinstance(spec.get(executable), str) or not isinstance(spec.get("cwd", "."), str):
            raise ValueError(f"{name}: expected a {executable} executable and optional working directory")
        extra_env = spec.get("env", {})
        if not isinstance(extra_env, dict) or not all(isinstance(v, str) for v in extra_env.values()):
            raise ValueError(f"{name}: env must map environment names to strings")
        cwd = (path.parent / spec.get("cwd", ".")).resolve()
        binary = (cwd / spec[executable]).resolve()
        if not cwd.is_dir() or not binary.is_file() or not os.access(binary, os.X_OK):
            raise ValueError(f"Cannot run {name}: check cwd and {executable} in {path}")
        options = spec.get("options", {})
        if not isinstance(options, dict):
            raise ValueError(f"{name}: options must be an object")
        blocked = {"url", "player", "games", "side", "level", "concurrency", "checkpoint", "confirm-start"}
        flags = ["--player", spec["player"]]
        for key, value in options.items():
            if not re.fullmatch(r"[a-z][a-z0-9-]*", key) or key in blocked:
                raise ValueError(f"Invalid player-specific option: {key}")
            flags.extend(["--" + key, str(value)])
        players.append((name, cwd, binary, flags, extra_env))
    return players


def seat_batches(side, games):
    if side != "balanced":
        return [(side, games)]
    return [(seat, n) for seat, n in (("first", (games+1)//2), ("second", games//2)) if n]


def archive_games(server, directory):
    archived = []
    for log in sorted((directory / "logs").rglob("game-*.jsonl")):
        with log.open() as stream:
            start = json.loads(next(stream))
        gid = start["game_id"]
        if log.name != f"game-{gid}.jsonl":
            raise ValueError(f"Game ID does not match {log.name}")
        game = server.get("/games/" + quote(gid, safe=""))
        if game["id"] != gid:
            raise ValueError(f"Wrong game returned for {gid}")
        games_dir = directory / "games"
        games_dir.mkdir(exist_ok=True)
        save(games_dir / f"{gid}.json", game)
        archived.append(game)
    return archived


def train_batch(server, player, level, side, n, directory):
    name, cwd, binary, flags, extra_env = player
    directory.mkdir(parents=True)
    env = {**os.environ, **server.client_env, **extra_env, "CLIENT_TOKEN": server.token,
           "CLIENT_BASE_URL": server.url, "CLIENT_LOG_DIR": str(directory / "logs")}
    print(f"{name}: {n} games as {side}", file=sys.stderr, flush=True)
    with (directory / "stdout.json").open("w") as out, (directory / "stderr.log").open("w") as err:
        proc = subprocess.run([binary, *flags, "--url", server.url, "--level", str(level),
                               "--side", side, "--games", str(n), "--concurrency", "1"],
                              cwd=cwd, env=env, stdout=out, stderr=err)
    games = archive_games(server, directory)
    if proc.returncode:
        raise ValueError(f"{name} exited with code {proc.returncode}. See {directory / 'stderr.log'}")
    report = json.loads((directory / "stdout.json").read_text())
    if report["games"] != n or len(games) != n:
        raise ValueError(f"{name}: expected {n} games, got report={report['games']}, histories={len(games)}")
    if any(g["level"] != level or (side != "random" and g["you_are"] != side) or
           g["status"] not in ("won", "lost", "lost_on_time") for g in games):
        raise ValueError(f"{name}: unexpected level, seat or status in completed game histories")
    stones = sum(g["stones"]["you"] for g in games if g["status"] != "lost_on_time")
    if stones != round(report["mean_stones"] * n):
        raise ValueError(f"{name}: report and histories disagree on stones")
    return dict(report, stones=stones, requested_side=side)


def run(args, server):
    if args.games < 1:
        raise ValueError("--games must be positive")
    players = load_players(args.config.resolve(), args.players)
    before = server.quota()
    needed = len(players) * args.games
    remaining = before["training_games"]["remaining"]
    if needed > remaining:
        raise ValueError(f"Need {needed} training games; {remaining} remain")
    args.out.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    dest = Path(tempfile.mkdtemp(prefix=stamp+"-", dir=args.out.resolve()))
    summary = {"server": server.url, "level": args.level, "games_per_player": args.games,
               "side": args.side, "quota_before": before, "status": "running", "players": {}}
    file = dest / "summary.json"
    print(f"Results: {dest}", file=sys.stderr, flush=True)
    save(file, summary)
    try:
        for player in players:
            name, cwd, binary, flags, _ = player
            result = {"cwd": str(cwd), "train": str(binary), "args": flags, "batches": [],
                      "games": 0, "won": 0, "lost": 0, "lost_on_time": 0, "stones": 0}
            summary["players"][name] = result
            save(file, summary)
            for side, n in seat_batches(args.side, args.games):
                batch = train_batch(server, player, args.level, side, n, dest/name/side)
                result["batches"].append(batch)
                for key in ("games", "won", "lost", "lost_on_time", "stones"):
                    result[key] += batch[key]
                result["mean_stones"] = result["stones"] / result["games"]
                save(file, summary)
            print(f"{name}: {result['won']}/{result['games']} wins, {result['stones']} stones "
                  f"({result['mean_stones']:.2f} per game)", flush=True)
        summary["quota_after"] = server.quota()
        summary["status"] = "complete"
    except (Exception, KeyboardInterrupt) as error:
        summary.update(status="stopped", error=str(error) or "Interrupted")
        raise
    finally:
        save(file, summary)


def compete(args, server):
    from competition_runner import supervise

    if args.stall_seconds <= 0:
        raise ValueError("--stall-seconds must be positive")
    (player,) = load_players(args.config.resolve(), [args.player], executable="compete")
    supervise(args, server, player)


def main():
    connection = argparse.ArgumentParser(add_help=False, argument_default=argparse.SUPPRESS)
    connection.add_argument("--url", help="Override the server URL")
    connection.add_argument("--env-file", type=Path, help="Client .env file for the selected server")
    fmt = argparse.RawDescriptionHelpFormatter
    local_example = "./scripts/owl-server.py tournament --player-a alpha-beta-score --player-b greedy --games 20 --seed 42"
    train_example = "./scripts/owl-server.py train --env-file .env.client.official --level 13 --players frozen --games 20 --side balanced"
    match_example = ("./scripts/owl-server.py compete --env-file .env.client.official2 --player frozen "
                     "--checkpoint logs/competition/next-match.json --service")
    examples = (f"Play two engines locally (no Owl token needed)\n  {local_example}\n\n"
                f"Train against level 13 (10 games per seat)\n  {train_example}\n\n"
                f"Start an official match (spends one competition attempt)\n  {match_example} --confirm-start\n\n"
                "Use the env file for your account. Run any command with --help for its options.")
    parser = argparse.ArgumentParser(description=__doc__, parents=[connection], epilog=examples,
                                     formatter_class=fmt)
    commands = parser.add_subparsers(dest="action", required=True)
    commands.add_parser("me", parents=[connection], help="Show used, limit and remaining counts")
    local = commands.add_parser("tournament", help="Play two engines against each other locally",
                                formatter_class=fmt, epilog=f"Example\n  {local_example}\n\n"
                                "Build the engine with: cmake --build --preset release --target tournament")
    local.add_argument("--binary", type=Path, default=ROOT/"build/presets/release/app/tournament/tournament",
                       help="Local tournament executable (defaults to the release preset build)")
    local.add_argument("--player-a", help="Engine selector for player A, e.g. alpha-beta-score")
    local.add_argument("--player-b", help="Engine selector for player B, e.g. greedy")
    for option, description in (("games", "Total games"), ("seed", "Random seed for openings"),
                                ("threads", "Tournament workers"), ("move-time-ms", "Time per move in milliseconds"),
                                ("max-depth", "Maximum search depth"), ("node-limit", "Search nodes per move")):
        local.add_argument("--" + option, type=int, help=description)
    local.add_argument("--output", help="Write tournament results to this file")
    train = commands.add_parser("train", parents=[connection], help="Run each configured player against one Owl level",
                                formatter_class=fmt, epilog=f"Example\n  {train_example}")
    train.add_argument("--config", type=Path, default=ROOT/"config/owl-players.json")
    train.add_argument("--players", nargs="+", metavar="NAME", help="Default: every player in config order")
    train.add_argument("--games", type=int, required=True, help="Total games per player")
    train.add_argument("--level", type=int, choices=range(1,14), required=True)
    train.add_argument("--side", choices=["balanced","first","second","random"], default="balanced")
    train.add_argument("--out", type=Path, default=ROOT/"logs/owl-runs")
    match = commands.add_parser("compete", parents=[connection], help="Start or resume one competition match",
                                formatter_class=fmt, epilog=f"Start with a fresh checkpoint\n  {match_example} --confirm-start\n\n"
                                f"Resume the same match\n  {match_example} --resume")
    mode = match.add_mutually_exclusive_group(required=True)
    mode.add_argument("--confirm-start", action="store_true", help="Start a match and spend one attempt")
    mode.add_argument("--resume", action="store_true", help="Continue the match ID stored in the checkpoint")
    match.add_argument("--checkpoint", type=Path, default=ROOT/"logs/competition/match.json",
                       help="Saved match ID (default: logs/competition/match.json)")
    match.add_argument("--config", type=Path, default=ROOT/"config/owl-players.json")
    match.add_argument("--player", default="frozen", help="Player name from the roster (default: frozen)")
    match.add_argument("--concurrency", type=int, choices=range(1, 21), metavar="1..20")
    match.add_argument("--stall-seconds", type=int, default=90, help="Restart after this long without game log progress")
    match.add_argument("--service", action="store_true", help="Run under a persistent systemd user service")
    match.add_argument("--service-worker", action="store_true", help=argparse.SUPPRESS)
    match.add_argument("--take-authorization", action="store_true", help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.action == "tournament":
        if not args.binary.is_file():
            raise ValueError(f"Tournament executable missing at {args.binary}. "
                             "Run cmake --preset release and cmake --build --preset release --target tournament")
        flags = []
        for option in ("player_a", "player_b", "games", "seed", "threads", "move_time_ms", "max_depth",
                       "node_limit", "output"):
            value = getattr(args, option)
            if value is not None:
                flags.extend(["--" + option.replace("_", "-"), str(value)])
        subprocess.run([args.binary.resolve(), *flags], check=True)
        return
    server = Server(getattr(args, "url", None), getattr(args, "env_file", None))
    if args.action == "me":
        print(json.dumps(server.quota(), indent=2))
    elif args.action == "compete":
        compete(args, server)
    else:
        run(args, server)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, OSError, subprocess.SubprocessError, URLError) as error:
        print(f"owl-server: {error}", file=sys.stderr)
        permanent = isinstance(error, (ValueError, KeyError, HTTPError))
        sys.exit(78 if "--service-worker" in sys.argv and permanent else 1)
