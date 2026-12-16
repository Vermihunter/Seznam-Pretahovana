"""Inject real process failures into a disposable competition on loopback."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import signal
import subprocess
import tempfile
import time
from urllib.request import Request, urlopen

ROOT = Path(__file__).resolve().parents[1]


def wait_for(check, seconds=30):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        value = check()
        if value:
            return value
        time.sleep(0.05)
    raise AssertionError(f"Timed out waiting for {check}")


def child_pid(parent):
    try:
        children = Path(f"/proc/{parent}/task/{parent}/children").read_text().split()
    except FileNotFoundError:
        return None
    return int(children[0]) if children else None


def exercise(directory, mock_binary, client, managed, uncertain=False, short_window=False):
    settings = {**os.environ, "MOCK_REQUEST_DELAY_MS": "4", "MOCK_MAX_MATCHES": "2"}
    if short_window:
        settings["MOCK_MATCH_WINDOW_MS"] = "500"
    mock = subprocess.Popen([mock_binary, "--env-file", "/dev/null", "--address", "127.0.0.1",
                             "--port", "0", "--test-token", "recovery-test"],
                            env=settings,
                            cwd=directory, stdout=subprocess.PIPE, text=True)
    job = None
    service_file = None
    try:
        greeting = mock.stdout.readline().strip()
        assert greeting.startswith("Listening on 127.0.0.1:"), greeting
        url = "http://" + greeting.split()[-1]
        envfile = directory / "mock.env"
        envfile.write_text(f"CLIENT_BASE_URL={url}\nCLIENT_TOKEN=recovery-test\nCLIENT_REQUEST_TIMEOUT_MS=800\n")
        checkpoint = directory / "match.json"
        config = directory / "roster.json"
        if uncertain:
            # Simulate the precise native-client window after POST, before saving the ID.
            fixture = directory / "client"
            fixture.write_text(
                "#!/usr/bin/env python3\nimport os, signal, sys\nfrom pathlib import Path\n"
                "from urllib.request import Request, urlopen\n"
                "if sys.argv[1] == 'start':\n"
                "    cp = sys.argv[sys.argv.index('--checkpoint') + 1]\n"
                "    Path(cp + '.pending').mkdir()\n"
                "    req = Request(os.environ['CLIENT_BASE_URL'] + '/matches', method='POST', "
                "headers={'Authorization':'Bearer recovery-test'})\n"
                "    urlopen(req).close()\n"
                "    os.kill(os.getpid(), signal.SIGKILL)\n"
                f"os.execv({str(client)!r}, [{str(client)!r}, *sys.argv[1:]])\n")
            fixture.chmod(0o700)
            client = fixture
        config.write_text(json.dumps({"players": {"fixture": {"player": "alpha-beta-score", "compete": str(client),
                                                               "options": {"max-depth": 37, "node-limit": 1000}}}}))
        command = [ROOT / "scripts/owl-server.py", "compete", "--env-file", envfile, "--config", config,
                   "--player", "fixture", "--checkpoint", checkpoint, "--stall-seconds", "2", "--concurrency", "4"]
        score_file = Path(str(checkpoint) + ".score.json")
        key = hashlib.sha256(os.fsencode(checkpoint)).hexdigest()[:16]
        unit = f"owl-competition-{key}.service"
        def ctl(*args):
            return subprocess.check_output(["systemctl", "--user", *args], text=True).strip()
        def main_pid():
            return int(ctl("show", "-p", "MainPID", "--value", unit)) if managed else job.pid

        with (directory / "stderr.log").open("w") as err:
            if managed:
                service_file = Path(os.environ.get("XDG_CONFIG_HOME") or Path.home()/".config")/"systemd/user"/unit
                subprocess.run([*command, "--confirm-start", "--service"], check=True, timeout=30)
            else:
                job = subprocess.Popen([*command, "--confirm-start"], stderr=err, stdout=subprocess.DEVNULL)
            wait_for(checkpoint.exists)
            if not uncertain and not short_window:
                supervisor = main_pid()
                worker = wait_for(lambda: child_pid(supervisor))
                assert subprocess.run([*command, "--resume"], capture_output=True).returncode != 0
                os.kill(worker, signal.SIGKILL)
                worker2 = wait_for(lambda: (pid := child_pid(supervisor)) and pid != worker and pid)
                os.kill(worker2, signal.SIGSTOP)
                wait_for(lambda: (pid := child_pid(supervisor)) and pid != worker2)
                if managed:
                    os.kill(supervisor, signal.SIGKILL)
                    wait_for(lambda: (pid := main_pid()) and pid != supervisor)
                    assert ctl("is-enabled", unit) == "enabled"
                    # Exercise boot entry point via a clean stop/start of the installed unit.
                    ctl("stop", unit)
                    # Accelerate the systemd watchdog only for this disposable unit.
                    dropin = Path(str(service_file) + ".d")
                    dropin.mkdir()
                    (dropin/"test.conf").write_text("[Service]\nWatchdogSec=8\nTimeoutAbortSec=1\nLimitCORE=0\n")
                    ctl("daemon-reload")
                    ctl("start", unit)
                    supervisor = main_pid()
                    wait_for(lambda: child_pid(supervisor))
                    os.kill(supervisor, signal.SIGSTOP)
                    wait_for(lambda: (pid := main_pid()) and pid != supervisor)
                else:
                    # Preserve the mock's match state while the connection times out.
                    mock.send_signal(signal.SIGSTOP)
                    try:
                        time.sleep(3)
                    finally:
                        mock.send_signal(signal.SIGCONT)
            wait_for(score_file.exists, 100)
            if job:
                assert job.wait(timeout=5) == 0, (directory/"stderr.log").read_text()
            if managed:
                wait_for(lambda: ctl("show", "-p", "ActiveState", "--value", unit) == "inactive")
        score = json.loads(score_file.read_text())
        assert score["status"] == "finished"
        finished = score["games"]["finished"]
        assert finished < 100 if short_window else finished == 100
        assert score["match_id"] == json.loads(checkpoint.read_text())["match_id"]
        checkpoint.write_text("{")  # Recover the native checkpoint from the durable ID.
        assert json.loads(subprocess.check_output([*command, "--resume"])) == score
        assert json.loads(checkpoint.read_text())["match_id"] == score["match_id"]
        assert subprocess.run([*command, "--confirm-start"], capture_output=True).returncode != 0
        with urlopen(Request(url + "/me", headers={"Authorization":"Bearer recovery-test"})) as response:
            assert json.load(response)["matches"] == 1
        print(f"PASS service={managed} uncertain_start={uncertain}: {finished} games, one attempt", flush=True)
    finally:
        if service_file and service_file.exists():
            subprocess.run(["systemctl", "--user", "disable", "--now", service_file.name], check=True)
            dropin = Path(str(service_file) + ".d")
            if dropin.exists():
                (dropin/"test.conf").unlink()
                dropin.rmdir()
            service_file.unlink()
            subprocess.run(["systemctl", "--user", "daemon-reload"], check=True)
        if job and job.poll() is None:
            worker = child_pid(job.pid)
            if worker:
                os.kill(worker, signal.SIGKILL)
            job.kill()
            job.wait()
        mock.terminate()
        mock.wait(timeout=10)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mock", type=Path)
    parser.add_argument("client", type=Path)
    parser.add_argument("--service", action="store_true")
    args = parser.parse_args()
    cases = [(False, False)] if args.service else [(False, False), (True, False), (False, True)]
    for uncertain, short_window in cases:
        with tempfile.TemporaryDirectory() as temp:
            exercise(Path(temp), args.mock.resolve(), args.client.resolve(), args.service, uncertain, short_window)
