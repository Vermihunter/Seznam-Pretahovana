"""Stone awards, outcomes and training-level comparisons."""

from chart_style import AMBER, BLUE, GRID, INK, MUTED, TEAL, grid, log_source, sheet, unavailable


def result_source(report):
    """Choose one consistent source for both overall awards and seat totals."""
    if "official" in report:
        return "Official final match summary", report["official"]["by_side"]
    return log_source(report), report["by_side"]


def overview(report):
    """Show match-level score and a common-scale comparison of both seats."""
    source, sides = result_source(report)
    official = report.get("official")
    games = report["results"]["games"]
    counts = report["results"]
    if official:
        games = f'{official["finished"]} / {official["scheduled"]}'
        counts = {key: sum(side[key] for side in sides.values()) for key in ("wins", "timeouts")}

    fig = sheet("Run overview", source, height=3.9)
    score = report["total_stones"]
    score_text = "—" if score is None else f"{score:,}"
    games_label = "Completed / scheduled" if official else "Completed games"
    items = [(score_text, "Awarded stones"), (games, games_label),
             (counts["wins"], "Wins"), (counts["timeouts"], "Timeouts")]
    for index, (value, label) in enumerate(items):
        x = .09 + index * .23
        fig.text(x, .61, str(value), size=24, weight="bold", color=TEAL if index == 0 else INK)
        fig.text(x, .54, label, size=10, color=MUTED)

    axis = fig.add_axes([.19, .16, .69, .23])
    axis.set_xlim(0, 37)
    axis.set_ylim(1.6, -.6)
    axis.set_yticks([0, 1], ["First seat", "Second seat"])
    axis.set_xlabel("Mean awarded stones per completed game")
    for row, side in enumerate(sides[name] for name in ("first", "second")):
        mean = side["mean_stones"]
        if mean is None:
            axis.text(.5, row, "No completed games", va="center", color=MUTED)
            continue
        axis.barh(row, mean, height=.45, color=(TEAL, BLUE)[row])
        axis.text(mean + .4, row, f"{mean:.2f}", va="center", weight="bold")
    grid(axis, direction="x")
    return fig


def distribution(report):
    """Plot logged per-game stone awards on the full board-size scale."""
    count = report["results"]["games"]
    fig = sheet("Score distribution", f"{log_source(report)}  ·  {count:,} completed games")
    axis = fig.subplots()
    values = report["score_distribution"]
    if not values:
        unavailable(axis, "No completed games with stone awards")
        return fig
    axis.bar([int(key) for key in values], list(values.values()), color=TEAL, width=.84)
    axis.set(xlim=(-1, 38), xlabel="Awarded stones per game", ylabel="Games")
    axis.set_xticks([0, 5, 10, 15, 20, 25, 30, 37])
    grid(axis, integer=True)
    return fig


def outcome_rows(axis, rows, title, origin):
    """Lay out exact counts with explicit column and source labels."""
    axis.set_axis_off()
    axis.set_title(f"{title}  ·  {origin}", loc="left", fontsize=11, weight="bold")
    labels = ["Group", "Games", "Wins", "Losses", "Timeouts", "Stones", "Mean stones"]
    data = []
    for group, score in rows:
        mean = score["mean_stones"]
        counts = [score[k] for k in ("games", "wins", "losses", "timeouts", "stones")]
        data.append([group, *counts, "—" if mean is None else f"{mean:.2f}"])
    table = axis.table(cellText=data, colLabels=labels, cellLoc="right",
                       colLoc="right", colWidths=[.15, .12, .10, .12, .15, .14, .22], bbox=[0, 0, 1, .95])
    table.auto_set_font_size(False)
    table.set_fontsize(10)
    for (row, column), cell in table.get_celld().items():
        cell.set_edgecolor(GRID)
        cell.visible_edges = "B"
        if row == 0:
            cell.set_text_props(color=MUTED, weight="bold")
        if column == 0:
            cell.set_text_props(ha="left")


def side_results(report):
    """Separate official seat results from level groups derived from completed logs."""
    source, sides = result_source(report)
    levels = sorted(report["by_level"].items(), key=lambda item: int(item[0]))
    height = 3.9
    if levels:
        height += 1 + .32 * (len(levels) + 1)
    fig = sheet("Results by seat", source, height=height)

    if levels:
        seat_axis, level_axis = fig.subplots(2, 1, gridspec_kw={"height_ratios": [2, .4 * (len(levels) + 1)]})
        fig.subplots_adjust(hspace=.92)
        rows = [(f"Level {key}", value) for key, value in levels]
        outcome_rows(level_axis, rows, "By difficulty level", log_source(report))
    else:
        seat_axis = fig.subplots()
    draw_outcomes(seat_axis, sides)
    return fig


def draw_outcomes(axis, sides):
    """Compare the count and composition of finished games in each seat."""
    if not any(side["games"] for side in sides.values()):
        unavailable(axis, "No completed games with a recorded seat")
        return

    offsets = [0, 0]
    for key, label, color in (("wins", "Wins", TEAL), ("losses", "Losses", BLUE),
                              ("timeouts", "Timeouts", AMBER)):
        values = [sides[name][key] for name in ("first", "second")]
        axis.barh([0, 1], values, left=offsets, height=.45, color=color, label=label)
        offsets = [offset + value for offset, value in zip(offsets, values)]

    axis.set_yticks([0, 1], ["First", "Second"])
    axis.invert_yaxis()
    axis.set_xlabel("Completed games")
    axis.legend(loc="lower left", bbox_to_anchor=(0, 1), frameon=False, ncol=3, borderaxespad=0)
    grid(axis, integer=True, direction="x")
