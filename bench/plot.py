#!/usr/bin/env python3
"""
Plot mimalloc-bench results produced by run-bench.sh (benchres.csv).

Generates:
  1. Per-benchmark wall-clock time and peak RSS bar charts:
       - bench_time.png
       - bench_rss.png
  2. Final ranking geometric-mean plots (normalized to Spillway = 1.00x):
       - geomean_time.png
       - geomean_rss.png

Usage:
    python3 bench/plot.py                       # auto-finds bench/results/ (or latest t*_r* dir)
    python3 bench/plot.py bench/results/t16_r3  # plot a specific run directory
    python3 bench/plot.py bench/results/benchres.csv
"""

from __future__ import annotations

import argparse
import math
import re
import statistics
import sys
from collections import defaultdict
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

ALLOC_ORDER = ["sp", "je", "mi", "tc", "sn", "sys"]

ALLOC_LABELS = {
    "sp": "Spillway (sp)",
    "je": "jemalloc (je)",
    "mi": "mimalloc (mi)",
    "tc": "tcmalloc (tc)",
    "sn": "snmalloc (sn)",
    "sys": "glibc (sys)",
}

ALLOC_COLORS = {
    "sp": "#10b981",   # emerald highlight for Spillway
    "je": "#3b82f6",   # blue
    "mi": "#8b5cf6",   # violet
    "tc": "#f59e0b",   # amber
    "sn": "#ec4899",   # pink
    "sys": "#64748b",  # slate
}

# Matches native mimalloc-bench benchres.csv lines:
# <test> <alloc> <time (SS.sss or MM:SS.sss)> <rss_kib> <user> <sys> <page-faults> <page-reclaims>
BENCHRES_RE = re.compile(
    r"^\s*([A-Za-z0-9_-]+)\s+([A-Za-z0-9_-]+)\s+((?:\d+:)?[0-9]*\.[0-9]+)\s+(\d+)(?:\s+([0-9]*\.[0-9]+)\s+([0-9]*\.[0-9]+)\s+(\d+)\s+(\d+))?\s*$"
)


def parse_elapsed(token: str) -> float:
    """Convert mimalloc-bench elapsed string ('2.034', '.624', or '0:9.955') to seconds."""
    if ":" in token:
        mins, secs = token.split(":", 1)
        return int(mins) * 60.0 + float(secs)
    return float(token)


def parse_benchres(csv_path: Path) -> list[dict]:
    """Parse native benchres.csv output produced by run-bench.sh / bench.sh."""
    rows: list[dict] = []
    for raw_line in csv_path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        m = BENCHRES_RE.match(line)
        if not m:
            continue
        rows.append({
            "test": m.group(1),
            "alloc": m.group(2),
            "time": parse_elapsed(m.group(3)),
            "rss": int(m.group(4)),
        })
    return rows


def filter_valid_tests(rows: list[dict], exclude: set[str]) -> tuple[list[dict], list[str]]:
    """Drop explicitly excluded tests and failed benchmarks (e.g., exit 127 -> 0.00s)."""
    by_test: dict[str, list[dict]] = defaultdict(list)
    for r in rows:
        by_test[r["test"]].append(r)

    skipped: list[str] = []
    valid_tests: set[str] = set()
    for test, t_rows in by_test.items():
        if test in exclude:
            skipped.append(f"{test} (excluded)")
            continue
        zero_runs = sum(1 for r in t_rows if r["time"] <= 0.0)
        if zero_runs > len(t_rows) * 0.25:
            skipped.append(f"{test} (failed / 0.00s runs)")
            continue
        valid_tests.add(test)

    return [r for r in rows if r["test"] in valid_tests], skipped


def aggregate(rows: list[dict], baseline: str = "sp"):
    """Compute per-benchmark mean/std and geometric-mean ranking across all valid tests."""
    tests = list(dict.fromkeys(r["test"] for r in rows))
    present = set(r["alloc"] for r in rows)
    allocs = [a for a in ALLOC_ORDER if a in present] + [
        a for a in dict.fromkeys(r["alloc"] for r in rows) if a not in ALLOC_ORDER
    ]

    grouped: dict[str, dict[str, list[dict]]] = defaultdict(lambda: defaultdict(list))
    for r in rows:
        grouped[r["test"]][r["alloc"]].append(r)

    stats: dict[str, dict[str, dict]] = defaultdict(dict)
    for t in tests:
        for a in allocs:
            vals = grouped[t].get(a, [])
            if not vals:
                continue
            times = [v["time"] for v in vals]
            rss_mib = [v["rss"] / 1024.0 for v in vals]
            stats[t][a] = {
                "time_mean": statistics.mean(times),
                "time_std": statistics.stdev(times) if len(times) > 1 else 0.0,
                "rss_mean": statistics.mean(rss_mib),
                "rss_std": statistics.stdev(rss_mib) if len(rss_mib) > 1 else 0.0,
            }

    ref = baseline if baseline in allocs else allocs[0]
    geomean: dict[str, dict[str, float]] = {}
    for a in allocs:
        t_ratios: list[float] = []
        r_ratios: list[float] = []
        for t in tests:
            if a not in stats[t] or ref not in stats[t]:
                continue
            if stats[t][ref]["time_mean"] > 0 and stats[t][a]["time_mean"] > 0:
                t_ratios.append(stats[t][a]["time_mean"] / stats[t][ref]["time_mean"])
            if stats[t][ref]["rss_mean"] > 0 and stats[t][a]["rss_mean"] > 0:
                r_ratios.append(stats[t][a]["rss_mean"] / stats[t][ref]["rss_mean"])

        geomean[a] = {
            "time": math.exp(sum(math.log(x) for x in t_ratios) / len(t_ratios)) if t_ratios else float("nan"),
            "rss": math.exp(sum(math.log(x) for x in r_ratios) / len(r_ratios)) if r_ratios else float("nan"),
        }

    return tests, allocs, stats, geomean, ref


def style_axes(ax, grid_axis: str = "y"):
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)
    ax.spines["left"].set_color("#cbd5e1")
    ax.spines["bottom"].set_color("#cbd5e1")
    ax.grid(axis=grid_axis, linestyle="--", linewidth=0.6, alpha=0.55, color="#cbd5e1")
    ax.set_axisbelow(True)


def plot_per_benchmark(
    tests: list[str],
    allocs: list[str],
    stats: dict,
    mean_key: str,
    std_key: str,
    title: str,
    ylabel: str,
    out_path: Path,
    ref: str = "sp",
):
    """Plot a clean multi-panel grid with one subplot per benchmark."""
    ncols = 4
    nrows = math.ceil(len(tests) / ncols)
    fig, axes = plt.subplots(nrows, ncols, figsize=(15.5, nrows * 3.1), dpi=300)
    axes_flat = np.array(axes).reshape(-1)
    colors = [ALLOC_COLORS.get(a, "#64748b") for a in allocs]
    x = np.arange(len(allocs))

    for idx, t in enumerate(tests):
        ax = axes_flat[idx]
        style_axes(ax, grid_axis="y")
        means = [stats[t][a][mean_key] if a in stats[t] else 0.0 for a in allocs]
        stds = [stats[t][a][std_key] if a in stats[t] else 0.0 for a in allocs]

        positive = [m for m in means if m > 0]
        use_log = len(positive) >= 2 and (max(positive) / min(positive) > 15.0)

        bars = ax.bar(
            x,
            means,
            yerr=None if use_log else stds,
            capsize=2.5,
            error_kw={"elinewidth": 0.8, "ecolor": "#334155"},
            color=colors,
            width=0.66,
            zorder=3,
        )
        for a_i, a in enumerate(allocs):
            if a == ref:
                bars[a_i].set_edgecolor("#0f172a")
                bars[a_i].set_linewidth(1.1)

        if use_log:
            ax.set_yscale("log")
            ax.set_ylim(min(positive) * 0.5, max(positive) * 2.8)
        else:
            top = max((m + s) for m, s in zip(means, stds)) if means else 1.0
            ax.set_ylim(0, top * 1.24 if top > 0 else 1.0)

        for bar, val in zip(bars, means):
            if val <= 0:
                continue
            fmt = f"{val:.2f}" if val < 10 else f"{val:.1f}"
            y_pos = val * 1.12 if use_log else val + (ax.get_ylim()[1] * 0.02)
            ax.text(
                bar.get_x() + bar.get_width() / 2.0,
                y_pos,
                fmt,
                ha="center",
                va="bottom",
                fontsize=7.2,
                color="#1e293b",
            )

        ax.set_title(f"{t}{' (log)' if use_log else ''}", fontsize=9.5, fontweight="bold", pad=6)
        ax.set_xticks(x)
        ax.set_xticklabels(allocs, fontsize=8.5)
        if idx % ncols == 0:
            ax.set_ylabel(ylabel, fontsize=8.5)

    for idx in range(len(tests), len(axes_flat)):
        axes_flat[idx].axis("off")

    fig.suptitle(title, fontsize=13, fontweight="bold", y=0.995)
    fig.tight_layout(rect=[0, 0, 1, 0.975])
    fig.savefig(out_path, dpi=300)
    plt.close(fig)


def plot_geomean_ranking(
    allocs: list[str],
    geomean: dict,
    metric_key: str,
    title: str,
    xlabel: str,
    out_path: Path,
    ref: str = "sp",
):
    """Plot final allocator ranking sorted best-to-worst by geometric mean (lower is better)."""
    ranked = sorted(allocs, key=lambda a: geomean[a][metric_key])
    vals = [geomean[a][metric_key] for a in ranked]
    labels = [f"#{i + 1}  {ALLOC_LABELS.get(a, a)}" for i, a in enumerate(ranked)]
    colors = [ALLOC_COLORS.get(a, "#64748b") for a in ranked]

    fig, ax = plt.subplots(figsize=(9.2, max(3.8, len(ranked) * 0.68)), dpi=300)
    style_axes(ax, grid_axis="x")

    y = np.arange(len(ranked))
    bars = ax.barh(y, vals, color=colors, height=0.58, zorder=3)
    for i, a in enumerate(ranked):
        if a == ref:
            bars[i].set_edgecolor("#0f172a")
            bars[i].set_linewidth(1.2)

    ax.axvline(1.0, color="#0f172a", linestyle="--", linewidth=1.0, alpha=0.75, zorder=4)

    max_v = max(vals) if vals else 1.0
    ax.set_xlim(0, max_v * 1.24)
    ax.set_yticks(y)
    ax.set_yticklabels(labels, fontsize=9.5)
    ax.invert_yaxis()  # Rank #1 at the top

    for i, (bar, a, v) in enumerate(zip(bars, ranked, vals)):
        if a == ref:
            tag = f"{v:.2f}x  (baseline)"
        elif v < 1.0:
            tag = f"{v:.2f}x  ({(1.0 - v) * 100:.1f}% lower)"
        else:
            tag = f"{v:.2f}x  (+{(v - 1.0) * 100:.1f}%)"
        ax.text(
            v + max_v * 0.02,
            bar.get_y() + bar.get_height() / 2.0,
            tag,
            ha="left",
            va="center",
            fontsize=8.8,
            fontweight="bold" if a == ref else "normal",
            color="#0f172a",
        )

    ax.set_xlabel(xlabel, fontsize=10, fontweight="bold")
    ax.set_title(title, fontsize=12, fontweight="bold", pad=12)
    fig.tight_layout()
    fig.savefig(out_path, dpi=300)
    plt.close(fig)


def discover_benchres(target: Path | None) -> Path:
    """Locate benchres.csv produced by run-bench.sh."""
    if target is None:
        script_dir = Path(__file__).resolve().parent
        candidates = [Path("bench/results"), script_dir / "results", Path(".")]
        target = next((c for c in candidates if c.exists()), Path("."))

    if target.is_file():
        return target

    if (target / "benchres.csv").exists():
        return target / "benchres.csv"

    # Pick the latest / highest-thread t*_r* directory inside bench/results/
    sub_csvs = sorted(target.glob("t*_r*/benchres.csv"))
    if sub_csvs:
        return sub_csvs[-1]

    raise FileNotFoundError(f"No benchres.csv found under {target}")


def main():
    parser = argparse.ArgumentParser(description="Plot Spillway run-bench.sh results (benchres.csv).")
    parser.add_argument("path", nargs="?", type=Path, help="Path to bench/results, a run subdir, or benchres.csv")
    parser.add_argument("--baseline", default="sp", help="Baseline allocator for geometric mean (default: sp)")
    parser.add_argument("--exclude", default="", help="Comma-separated benchmark names to exclude")
    args = parser.parse_args()

    csv_path = discover_benchres(args.path)
    exclude = {x.strip() for x in args.exclude.split(",") if x.strip()}

    raw_rows = parse_benchres(csv_path)
    if not raw_rows:
        print(f"error: no benchmark rows parsed from {csv_path}", file=sys.stderr)
        sys.exit(1)

    rows, skipped = filter_valid_tests(raw_rows, exclude)
    if skipped:
        print(f"Skipped benchmarks: {', '.join(skipped)}")

    tests, allocs, stats, geomean, ref = aggregate(rows, baseline=args.baseline)
    out_dir = csv_path.parent / "plots"
    out_dir.mkdir(parents=True, exist_ok=True)
    run_label = csv_path.resolve().parent.name

    # 1. Per-benchmark Time & RSS plots
    plot_per_benchmark(
        tests, allocs, stats,
        mean_key="time_mean",
        std_key="time_std",
        title=f"Wall-Clock Execution Time per Benchmark ({run_label}, mean ± std)",
        ylabel="Time (seconds)",
        out_path=out_dir / "bench_time.png",
        ref=ref,
    )
    plot_per_benchmark(
        tests, allocs, stats,
        mean_key="rss_mean",
        std_key="rss_std",
        title=f"Peak Resident Set Size (RSS) per Benchmark ({run_label}, mean ± std)",
        ylabel="Peak RSS (MiB)",
        out_path=out_dir / "bench_rss.png",
        ref=ref,
    )

    # 2. Final Ranking Geomean plots (Wall Clock & RSS)
    plot_geomean_ranking(
        allocs, geomean,
        metric_key="time",
        title=f"Final Ranking — Geometric Mean Wall-Clock Time ({run_label}, lower is better)",
        xlabel=f"Geometric Mean Relative Time ({ref} = 1.00x)",
        out_path=out_dir / "geomean_time.png",
        ref=ref,
    )
    plot_geomean_ranking(
        allocs, geomean,
        metric_key="rss",
        title=f"Final Ranking — Geometric Mean Peak RSS ({run_label}, lower is better)",
        xlabel=f"Geometric Mean Relative Peak RSS ({ref} = 1.00x)",
        out_path=out_dir / "geomean_rss.png",
        ref=ref,
    )

    print(f"Saved 4 plots to {out_dir}/:")
    print("  - bench_time.png")
    print("  - bench_rss.png")
    print("  - geomean_time.png")
    print("  - geomean_rss.png")


if __name__ == "__main__":
    main()
