"""Supervise one paid match. After creation all retries use the saved match ID."""
import fcntl
import hashlib
from http.client import IncompleteRead
import json
import os
from pathlib import Path
import subprocess
import socket
import sys
import tempfile
import time
from urllib.error import HTTPError, URLError
from urllib.parse import quote


def persist(path, value):
    """Publish a complete file and sync its directory before depending on it."""
    fd, tmp = tempfile.mkstemp(dir=path.parent, prefix=path.name + ".")
    try:
        with os.fdopen(fd, "w") as stream:
            json.dump(value, stream)
            stream.write("\n")
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(tmp, path)
        fd = os.open(path.parent, os.O_RDONLY)
        try:
            os.fsync(fd)
        finally:
            os.close(fd)
    finally:
        Path(tmp).unlink(missing_ok=True)


def watchdog_tick():
    address = os.environ.get("NOTIFY_SOCKET")
    if address:
        with socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM) as sock:
            sock.sendto(b"WATCHDOG=1", address.replace("@", "\0", 1) if address.startswith("@") else address)


def read_server(server, path):
    delay = 1
    while True:
        watchdog_tick()
        try:
            return server.get(path)
        except HTTPError as error:
            if error.code not in (408, 429) and error.code < 500:
                raise
            message = f"HTTP {error.code}"
        except (URLError, OSError, EOFError, IncompleteRead, json.JSONDecodeError) as error:
            message = str(error)
        print(f"Reading {path}: {message}. Retrying in {delay}s.", file=sys.stderr, flush=True)
        time.sleep(delay)
        delay = min(5, delay * 2)


def match_ids(server):
    return {match["id"] for match in read_server(server, "/matches")["matches"]}


def checkpoint_id(checkpoint):
    match_id = json.loads(checkpoint.read_text())["match_id"]
    if not isinstance(match_id, str) or not match_id.strip() or match_id.startswith("--"):
        raise ValueError(f"Invalid match ID in {checkpoint}")
    return match_id


def recover_id(checkpoint, state, server):
    recorded = state.get("match_id")
    if recorded:
        try:
            current = checkpoint_id(checkpoint)
        except (FileNotFoundError, ValueError, KeyError):
            persist(checkpoint, {"match_id": recorded})
        else:
            if current != recorded:
                raise ValueError(f"{checkpoint} disagrees with the recorded attempt")
        return recorded
    if checkpoint.exists():
        return checkpoint_id(checkpoint)
    staged = Path(str(checkpoint) + ".pending") / "match.json"
    if staged.is_file():
        try:
            match_id = checkpoint_id(staged)
        except (ValueError, KeyError):
            pass  # The client may have died halfway through this write.
        else:
            persist(checkpoint, {"match_id": match_id})
            return match_id
    if "before" not in state or not staged.parent.is_dir():
        raise ValueError(f"No match ID available at {checkpoint}. Check the server's match list.")
    before = set(state["before"])
    after = match_ids(server)
    added = after - before
    if not before <= after or len(added) != 1:
        raise ValueError(f"Cannot identify a unique new match for {checkpoint}. "
                         "Check GET /matches and save the verified match_id before resuming.")
    match_id, = added
    persist(checkpoint, {"match_id": match_id})
    return match_id


def heartbeat(logs):
    # The native client flushes a JSONL record as it plays each turn.
    return max((log.stat().st_mtime_ns for log in logs.glob("game-*.jsonl")), default=0)


def run_child(command, cwd, env, lock, logs, stall, record_id):
    last_write = heartbeat(logs)
    active = time.monotonic()
    with tempfile.TemporaryFile() as output:
        child = subprocess.Popen(command, cwd=cwd, env=env, stdout=output,
                                 pass_fds=(lock.fileno(),), restore_signals=False)
        try:
            while child.poll() is None:
                record_id()
                watchdog_tick()
                try:
                    child.wait(timeout=min(2, stall))
                except subprocess.TimeoutExpired:
                    stamp = heartbeat(logs)
                    if stamp != last_write:
                        active, last_write = time.monotonic(), stamp
                    elif time.monotonic() - active >= stall:
                        print(f"No game log progress for {stall}s. Restarting player.",
                              file=sys.stderr, flush=True)
                        break
        finally:
            if child.poll() is None:
                child.terminate()
                try:
                    child.wait(timeout=2)
                except subprocess.TimeoutExpired:
                    child.kill()
                    child.wait()
        output.seek(0)
        return child.returncode, output.read()


def unit_arg(value):
    value = str(value)
    if any(ord(c) < 32 for c in value):
        raise ValueError("Invalid control character in service arguments")
    return '"' + value.replace('\\', '\\\\').replace('"', '\\"').replace('%', '%%').replace('$', '$$') + '"'


def install_service(args, server, checkpoint):
    if not getattr(args, "env_file", None):
        raise ValueError("--service needs an --env-file the user service can read after login or reboot")
    key = hashlib.sha256(os.fsencode(checkpoint)).hexdigest()[:16]
    unit = f"owl-competition-{key}.service"
    directory = Path(os.environ.get("XDG_CONFIG_HOME") or Path.home()/".config") / "systemd/user"
    directory.mkdir(parents=True, exist_ok=True)
    command = [sys.executable, Path(__file__).with_name("owl-server.py").resolve(), "compete",
               "--resume", "--service-worker", "--checkpoint", checkpoint, "--url", server.url,
               "--env-file", args.env_file.resolve(), "--player", args.player,
               "--config", args.config.resolve(), "--stall-seconds", args.stall_seconds]
    if args.concurrency is not None:
        command += ["--concurrency", args.concurrency]
    if args.confirm_start:
        command.append("--take-authorization")
    text = ("[Unit]\nDescription=Recover a checkpointed Owl competition match\nStartLimitIntervalSec=0\n"
            "[Service]\nType=simple\nRestart=always\nRestartSec=1\nRestartPreventExitStatus=0 78\n"
            "WatchdogSec=120\nNotifyAccess=main\n"
            "KillMode=control-group\nTimeoutStopSec=3\nExecStart=" + " ".join(map(unit_arg, command)) +
            "\n[Install]\nWantedBy=default.target\n")
    path = directory / unit
    with tempfile.NamedTemporaryFile(mode="w", dir=directory, delete=False) as stream:
        stream.write(text)
    os.replace(stream.name, path)
    subprocess.run(["systemctl", "--user", "daemon-reload"], check=True)
    subprocess.run(["systemctl", "--user", "enable", "--now", unit], check=True)
    print(f"Follow the match: journalctl --user -fu {unit}", file=sys.stderr)


def supervise(args, server, player):
    name, cwd, binary, flags, extra_env = player
    cp = args.checkpoint.resolve()
    cp.parent.mkdir(parents=True, exist_ok=True)
    intent = Path(str(cp) + ".attempt.json")
    result = Path(str(cp) + ".score.json")
    env = {**os.environ, **server.client_env, **extra_env, "CLIENT_TOKEN": server.token,
           "CLIENT_BASE_URL": server.url}
    env.setdefault("CLIENT_LOG_DIR", str(cp) + ".logs")
    logs = cwd / env["CLIENT_LOG_DIR"]
    if args.concurrency is not None:
        flags.extend(["--concurrency", str(args.concurrency)])
    with Path(str(cp) + ".lock").open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            if args.service_worker:
                # The launcher is still publishing the unit or an orphan is playing.
                fcntl.flock(lock, fcntl.LOCK_EX)
            else:
                raise ValueError(f"Another player or supervisor owns {cp}") from None
        state = json.loads(intent.read_text()) if intent.exists() else {}
        if state and (state["server"], state["player"]) != (server.url, name):
            raise ValueError("Checkpoint belongs to another server or player")
        if args.confirm_start:
            already_started = state and state.get("phase") != "authorized"
            if already_started or cp.exists() or result.exists() or Path(str(cp) + ".pending").exists():
                raise ValueError(f"Attempt already recorded for {cp}. Use --resume.")
            if args.service and not getattr(args, "env_file", None):
                raise ValueError("--service requires --env-file")
            state = {"server": server.url, "player": name, "phase": "authorized"}
            persist(intent, state)
        if args.service:
            install_service(args, server, cp)
            return
        if result.exists() and (cp.exists() or state.get("match_id")):
            score = json.loads(result.read_text())
            if score.get("match_id") == recover_id(cp, state, server) and score.get("status") == "finished":
                print(json.dumps(score))
                return
            raise ValueError(f"Saved result disagrees with {cp}")
        start = (args.confirm_start or args.take_authorization) and state.get("phase") == "authorized" and not cp.exists()
        if start:
            # Commit the pre-POST snapshot before handing the only start to the child.
            state.update(phase="submitted", before=sorted(match_ids(server)))
            persist(intent, state)
            command = ["start", "--confirm-start", "--checkpoint", str(cp)]
        else:
            command = ["resume", recover_id(cp, state, server)]
        def record_id():
            if "match_id" not in state and cp.is_file():
                state.update(server=server.url, player=name, phase="submitted", match_id=checkpoint_id(cp))
                persist(intent, state)

        delay = 1
        while True:
            print(f"{name}: {command[0]} on {server.url} (checkpoint {cp})", file=sys.stderr, flush=True)
            code, output = run_child([binary, *command, *flags, "--url", server.url],
                                     cwd, env, lock, logs, args.stall_seconds, record_id)
            match_id = recover_id(cp, state, server)
            record_id()
            if code == 0:
                try:
                    score = json.loads(output)
                except (ValueError, UnicodeError):
                    score = None
                if isinstance(score, dict) and score.get("match_id") == match_id and score.get("status") == "finished":
                    persist(result, score)
                    print(json.dumps(score))
                    return
            print(f"Player exited ({code}). Checking match {match_id}.", file=sys.stderr, flush=True)
            snapshot = read_server(server, "/matches/" + quote(match_id, safe=""))
            if snapshot["id"] != match_id:
                raise ValueError("Server returned a different match ID")
            if snapshot["status"] == "finished":
                score = {k: snapshot[k] for k in ("status", "games", "stones", "first", "second")}
                score["match_id"] = match_id
                persist(result, score)
                print(json.dumps(score))
                return
            if snapshot["status"] != "playing":
                raise ValueError(f"Unexpected match status: {snapshot['status']}")
            command = ["resume", match_id]
            time.sleep(delay)
            delay = min(5, delay * 2)
