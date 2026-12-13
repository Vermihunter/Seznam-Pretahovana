"""Shared typography and layout for the static run reports."""

from matplotlib.figure import Figure
from matplotlib.ticker import MaxNLocator

INK = "#152b40"
TEAL = "#167568"
BLUE = "#466889"
AMBER = "#985523"
MUTED = "#506579"
GRID = "#d9e2e8"
STYLE = {
    "font.family": "DejaVu Sans", "font.size": 10, "text.color": INK,
    "axes.labelcolor": MUTED, "xtick.color": MUTED, "ytick.color": MUTED,
    "axes.spines.top": False, "axes.spines.right": False, "axes.spines.left": False,
    "axes.edgecolor": GRID, "svg.fonttype": "none", "svg.hashsalt": "pretahovana",
}


def sheet(title, subtitle, height=4):
    """Give each chart a fixed-width header and a short provenance line."""
    fig = Figure(figsize=(8, height), facecolor="white")
    fig.text(.09, 1 - .38 / height, title, size=20, weight="bold")
    fig.text(.09, 1 - .68 / height, subtitle, color=MUTED)
    fig.subplots_adjust(left=.12, right=.95, top=1 - 1.02 / height, bottom=.65 / height)
    return fig


def grid(axis, integer=False, direction="y"):
    """Align the value axis with light guides and readable tick intervals."""
    axis.set_axisbelow(True)
    axis.grid(axis=direction, color=GRID, linewidth=.7)
    if integer:
        scale = axis.yaxis if direction == "y" else axis.xaxis
        scale.set_major_locator(MaxNLocator(integer=True, nbins=5))


def unavailable(axis, message):
    """Use the plot area to identify a missing measurement."""
    axis.set_axis_off()
    axis.text(.5, .5, message, transform=axis.transAxes, ha="center", color=MUTED)


def log_source(report):
    """Describe the logged sample independently of any official totals."""
    if report["partial"]:
        return "Partial log evidence"
    return "Game logs"
