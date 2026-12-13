"""Verify published SVG contents without a display or a network connection."""

import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from xml.etree import ElementTree

FIXTURES = Path(__file__).parent / "fixtures"
sys.path.insert(0, str(FIXTURES.parents[1]))
from run_charts import write_charts
from run_summary import summarize_run


class RunChartsTest(unittest.TestCase):
    """Exercise all five SVGs using the same synthetic logs as the parser tests."""

    def setUp(self):
        """Keep logs and rendered files in an isolated directory."""
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.output = self.root / "charts"

    def render(self, *names, official=None):
        """Round-trip the report through JSON and read the visible labels from every SVG."""
        for name in names:
            shutil.copyfile(FIXTURES / f"game-{name}.jsonl", self.root / f"game-{name}.jsonl")
        report = summarize_run(self.root, official)
        paths = write_charts(json.loads(json.dumps(report)), self.output)
        self.assertEqual({path.stem for path in paths}, {
            "overview", "score-distribution", "results-by-side", "search-performance",
            "submission-latency"})
        labels = {}
        for path in paths:
            svg = ElementTree.parse(path).getroot()
            self.assertTrue(svg.tag.endswith("}svg"))
            labels[path.stem] = {node.text for node in svg.findall(".//{*}text")}
        return labels

    def test_scored_run(self):
        """Expose counts, timing units, percentiles, difficulty and game phases."""
        charts = self.render("normal", "resume", "timeout")
        self.assertTrue({"35", "Completed games", "Wins", "Timeouts"} <= charts["overview"])
        self.assertTrue({"Level 8", "Level 14", "First", "Second"} <= charts["results-by-side"])
        self.assertTrue({"Opening", "Midgame", "Endgame", "Nodes / second",
                         "MCTS depth (plies)"} <= charts["search-performance"])
        self.assertTrue({"Median", "P95", "P99", "0.012 ms"} <= charts["submission-latency"])

    def test_empty_and_incomplete(self):
        """Label missing measurements even when refreshing an existing output directory."""
        self.render("normal")
        (self.root / "game-normal.jsonl").unlink()
        for names in ((), ("partial",)):
            with self.subTest(names=names):
                charts = self.render(*names)
                self.assertIn("—", charts["overview"])
                self.assertIn("Partial log evidence", charts["overview"])
                self.assertIn("No completed games with stone awards", charts["score-distribution"])
                self.assertIn("No submission latency recorded", charts["submission-latency"])
                self.assertIn("No search time, depth or throughput recorded", charts["search-performance"])

    def test_official_totals_with_missing_logs(self):
        """Keep official totals and scheduled games distinct from the logged distribution."""
        path = self.root / "official.json"
        path.write_text(json.dumps({
            "match_id": "sample", "status": "finished", "stones": 25,
            "games": {"total": 3, "issued": 1, "finished": 1, "playing": 0},
            "first": {"games": 1, "won": 1, "lost_on_time": 0, "stones": 25},
            "second": {"games": 0, "won": 0, "lost_on_time": 0, "stones": 0},
        }))
        charts = self.render(official=path)
        self.assertTrue({"25", "1 / 3", "Official final match summary"} <= charts["overview"])
        self.assertIn("No completed games with stone awards", charts["score-distribution"])
