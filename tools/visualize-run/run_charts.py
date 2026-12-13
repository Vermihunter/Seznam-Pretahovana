"""Write static SVG charts from an in-memory or JSON-decoded run summary."""

from pathlib import Path
from tempfile import TemporaryDirectory

from matplotlib import rc_context
from matplotlib.backends.backend_svg import FigureCanvasSVG

from chart_style import STYLE
from performance_charts import search_performance, submission_latency
from result_charts import distribution, overview, side_results


def write_charts(report, output_directory):
    """Render all five charts headlessly before replacing existing report files."""
    output = Path(output_directory)
    output.mkdir(parents=True, exist_ok=True)
    renderers = {
        "overview.svg": overview,
        "score-distribution.svg": distribution,
        "results-by-side.svg": side_results,
        "search-performance.svg": search_performance,
        "submission-latency.svg": submission_latency,
    }
    # Keep prior charts intact if a renderer cannot consume the supplied summary.
    with TemporaryDirectory(dir=output) as temporary, rc_context(STYLE):
        staging = Path(temporary)
        for name, render in renderers.items():
            figure = render(report)
            title = figure.texts[0].get_text()
            FigureCanvasSVG(figure).print_svg(staging / name, metadata={"Title": title, "Date": None})
        for name in renderers:
            (staging / name).replace(output / name)
    return [output / name for name in renderers]
