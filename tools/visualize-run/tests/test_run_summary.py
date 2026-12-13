"""Regression tests for log-only and official competition results."""

import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest

FIXTURES = Path(__file__).parent / "fixtures"
sys.path.insert(0, str(FIXTURES.parents[1]))
from run_summary import summarize_run


class RunSummaryTest(unittest.TestCase):
    """Build isolated runs from small, synthetic append-only game logs."""

    def setUp(self):
        """Create a fresh run directory for each scenario."""
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)

    def fixture(self, name):
        """Install one game log in the run."""
        path = self.root / f"game-{name}.jsonl"
        shutil.copyfile(FIXTURES / path.name, path)
        return path

    def append(self, path, **changes):
        """Repeat the last event with selected field changes."""
        event = json.loads(path.read_text().splitlines()[-1])
        event.update(changes)
        with path.open("a") as out:
            print(json.dumps(event), file=out)

    def official(self, **changes):
        """Write a final server score containing two unissued games."""
        summary = {
            "match_id": "sample", "status": "finished", "stones": 20,
            "games": {"total": 3, "issued": 1, "finished": 1, "playing": 0},
            "first": {"games": 1, "won": 1, "lost_on_time": 0, "stones": 20},
            "second": {"games": 0, "won": 0, "lost_on_time": 0, "stones": 0},
        }
        path = self.root / "official.json"
        path.write_text(json.dumps({**summary, **changes}))
        return path

    def test_scoring_and_measured_telemetry(self):
        """Count each game once and keep unavailable metrics out of quantiles."""
        for name in ("normal", "resume", "timeout"):
            self.fixture(name)
        report = summarize_run(self.root)
        self.assertEqual(report["results"], dict(games=3, wins=1, losses=1, timeouts=1,
                                                stones=35, mean_stones=35/3))
        self.assertEqual(report["score_distribution"], {0: 1, 15: 1, 20: 1})
        self.assertEqual(report["resumed"], 1)
        self.assertEqual(report["by_level"][8]["stones"], 15)
        self.assertEqual(report["by_side"]["first"]["timeouts"], 1)
        self.assertEqual(report["telemetry"]["search_us"],
                         dict(count=2, median=200, p95=290, p99=298))
        self.assertEqual(report["telemetry"]["nodes_per_second"]["median"], 200000)
        self.assertEqual(report["by_ply"][5]["mcts_completed_simulations"]["median"], 7)
        self.assertEqual(report["telemetry"]["latency_us"]["count"], 1)
        self.assertEqual(report["source"], "logs")
        self.assertFalse(report["partial"])

    def test_incomplete_and_malformed(self):
        """Missing results and measurements stay distinguishable from measured zero."""
        self.fixture("partial")
        self.fixture("malformed")
        report = summarize_run(self.root)
        self.assertEqual(report["incomplete"], 2)
        self.assertEqual(len(report["issues"]), 2)
        self.assertTrue(report["partial"])
        self.assertIsNone(report["total_stones"])
        self.assertIsNone(report["results"]["mean_stones"])
        self.assertEqual(report["telemetry"], {})

    def test_conflicting_terminals(self):
        """Exclude an ambiguous game regardless of the order of its terminal lines."""
        path = self.fixture("normal")
        self.append(path, stones={"you": 23, "owl": 14})
        self.fixture("timeout")
        report = summarize_run(self.root)
        self.assertTrue(report["partial"])
        self.assertEqual(report["results"]["games"], 1)
        self.assertEqual(report["total_stones"], 0)

    def test_mixed_configuration_and_directories(self):
        """Report incompatible player identities and ambiguous run roots."""
        path = self.fixture("partial")
        start = json.loads(path.read_text().splitlines()[0])
        self.append(path, **start, player="greedy")
        self.fixture("normal")
        with self.assertRaisesRegex(ValueError, "mixed player"):
            summarize_run(self.root)
        other = self.root / "another"
        other.mkdir()
        path.rename(other / path.name)
        with self.assertRaisesRegex(ValueError, "multiple log directories"):
            summarize_run(self.root)

    def test_official_authority(self):
        """Use the official score even when the log directory is incomplete."""
        path = self.official()
        report = summarize_run(self.root, path)
        self.assertEqual(report["total_stones"], 20)
        self.assertEqual(report["official"]["unissued"], 2)
        self.assertTrue(report["partial"])
        self.assertTrue(report["issues"])
        self.fixture("normal")
        matched = summarize_run(self.root, path)
        self.assertFalse(matched["partial"])
        self.assertEqual(matched["source"], "official")

    def test_official_game_list_and_invalid_summary(self):
        """Check individual results even when aggregate totals agree."""
        self.fixture("normal")
        entry = dict(game="normal", status="won", stones=20, you_are="second")
        report = summarize_run(self.root, self.official(list=[entry]))
        self.assertIn("official game result differs from log", report["issues"])
        with self.assertRaisesRegex(ValueError, "stone totals"):
            summarize_run(self.root, self.official(stones=19))
        with self.assertRaisesRegex(ValueError, "status"):
            summarize_run(self.root, self.official(status="playing"))
