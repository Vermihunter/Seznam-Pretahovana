"""Timing and search measurements from logged turns."""

from math import nan

from chart_style import AMBER, BLUE, GRID, MUTED, TEAL, grid, log_source, sheet, unavailable

QUANTILES = (("median", "Median", TEAL, "-"), ("p95", "P95", BLUE, "--"),
             ("p99", "P99", AMBER, ":"))


def submission_latency(report):
    """Report observed end-to-end resolution times in milliseconds."""
    stats = report["telemetry"].get("latency_us")
    source = log_source(report)
    if stats:
        source += f'  ·  {stats["count"]:,} resolved turns'
    fig = sheet("Submission latency", source)
    axis = fig.subplots()
    if not stats:
        unavailable(axis, "No submission latency recorded")
        return fig

    values = [stats[key] / 1000 for key, *_ in QUANTILES]
    bars = axis.barh([label for _, label, _, _ in QUANTILES], values,
                     color=[color for _, _, color, _ in QUANTILES], height=.52)
    axis.bar_label(bars, labels=[f"{v:,.3f} ms" for v in values], padding=5)
    axis.set_xlim(0, max(values) * 1.28 or 1)
    axis.invert_yaxis()
    axis.set_xlabel("Submission and recovery time (ms)")
    grid(axis, direction="x")
    return fig


def phase_panel(axis, plies, metric, label, divisor):
    """Plot per-ply quantiles with gaps where the corresponding measurement is absent."""
    for key, legend, color, style in QUANTILES:
        values = [plies.get(ply, {}).get(metric, {}).get(key, nan) / divisor
                  for ply in range(38)]
        axis.plot(range(38), values, label=legend, color=color, linestyle=style,
                  linewidth=1.6, marker=".", markersize=4)

    # The evaluator changes phase at 13 and 25 occupied holes on the 37-hole board.
    for boundary in (12.5, 24.5):
        axis.axvline(boundary, color=GRID, linewidth=1)
    axis.set_ylabel(label)
    axis.set_ylim(bottom=0)
    axis.set_xlim(-.5, 37.5)
    grid(axis)


def search_performance(report):
    """Display measured search time, depth and throughput across game phases."""
    fields = [("search_us", "Search time (ms)", 1000),
              ("completed_depth", "Depth (plies)", 1),
              ("nodes_per_second", "Nodes / second", 1),
              ("mcts_max_depth", "MCTS depth (plies)", 1),
              ("mcts_completed_simulations", "MCTS simulations", 1)]
    active = [field for field in fields if field[0] in report["telemetry"]]
    fig = sheet("Search performance", f"{log_source(report)}  ·  Percentiles at each recorded ply",
                height=2.2 + 1.65 * max(1, len(active)))
    if not active:
        unavailable(fig.subplots(), "No search time, depth or throughput recorded")
        return fig

    axes = fig.subplots(len(active), 1, sharex=True, squeeze=False).ravel()
    fig.subplots_adjust(left=.16, top=1 - 1.50 / fig.get_figheight(), hspace=.34)
    plies = {int(ply): values for ply, values in report["by_ply"].items()}
    for axis, (metric, label, divisor) in zip(axes, active):
        phase_panel(axis, plies, metric, label, divisor)
    for x, label in ((6, "Opening"), (18.5, "Midgame"), (31, "Endgame")):
        axes[0].text(x, 1.04, label, transform=axes[0].get_xaxis_transform(),
                     ha="center", color=MUTED)
    fig.legend(*axes[0].get_legend_handles_labels(), loc="upper right",
               bbox_to_anchor=(.96, 1 - .78 / fig.get_figheight()), ncol=3, frameon=False)
    axes[-1].set_xlabel("Occupied holes (ply)")
    return fig
