"""Exercise the standalone command with only local inputs."""

import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

TOOL = Path(__file__).resolve().parents[1]
FIXTURES = TOOL / "tests" / "fixtures"


class VisualizeCliTest(unittest.TestCase):
    """Check artifacts, diagnostics and input preservation at the process boundary."""

    def setUp(self):
        """Isolate input and output from the checkout and working directory."""
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.logs = self.root / "logs"
        self.logs.mkdir()
        self.output = self.root / "charts"

    def run_cli(self, *args):
        """Launch the documented entry point as an external user would."""
        return subprocess.run(
            [sys.executable, TOOL / "visualize_run.py", self.logs, "--output", self.output, *args],
            cwd=self.root, capture_output=True, text=True, timeout=30,
        )

    def test_partial_run(self):
        """Generate the six expected artifacts and preserve the original JSONL bytes."""
        for name in ("normal", "partial"):
            shutil.copy(FIXTURES / f"game-{name}.jsonl", self.logs)
        before = {path: path.read_bytes() for path in self.logs.iterdir()}
        run = self.run_cli()
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertIn("Incomplete games: 1", run.stderr)
        self.assertEqual(before, {path: path.read_bytes() for path in self.logs.iterdir()})
        self.assertEqual(len(list(self.output.glob("*.svg"))), 5)
        report = json.loads((self.output / "summary.json").read_text())
        self.assertEqual(report["total_stones"], 20)
        self.assertEqual(report["source"], "logs")

    def test_official_summary(self):
        """Prefer the authoritative score and protect its input file on a retry."""
        self.output.mkdir()
        official = self.root / "summary.json"
        official.write_text(json.dumps({
            "match_id": "private-fixture-id", "status": "finished", "stones": 25,
            "games": {"total": 2, "issued": 1, "finished": 1, "playing": 0},
            "first": {"games": 1, "won": 1, "lost_on_time": 0, "stones": 25},
            "second": {"games": 0, "won": 0, "lost_on_time": 0, "stones": 0},
        }))
        run = self.run_cli("--match-summary", official)
        self.assertEqual(run.returncode, 0, run.stderr)
        report = json.loads((self.output / "summary.json").read_text())
        self.assertEqual((report["source"], report["total_stones"]), ("official", 25))
        for artifact in self.output.iterdir():
            self.assertNotIn("private-fixture-id", artifact.read_text())

        self.output = self.root
        original = official.read_bytes()
        collision = self.run_cli("--match-summary", official)
        self.assertNotEqual(collision.returncode, 0)
        self.assertEqual(official.read_bytes(), original)
        self.assertFalse((self.root / "overview.svg").exists())

    def test_invalid_input(self):
        """Reject empty inputs and invalid official JSON before publishing artifacts."""
        empty = self.run_cli()
        self.assertNotEqual(empty.returncode, 0)
        self.assertIn("no game-*.jsonl files", empty.stderr)
        self.assertFalse(self.output.exists())

        broken = self.root / "broken.json"
        broken.write_text("{")
        invalid = self.run_cli("--match-summary", broken)
        self.assertNotEqual(invalid.returncode, 0)
        self.assertIn("Report generation failed", invalid.stderr)
        self.assertNotIn("Traceback", invalid.stderr)
        self.assertFalse(self.output.exists())
