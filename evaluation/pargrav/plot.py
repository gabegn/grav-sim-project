#!/usr/bin/env python3
"""Figures and tables of the pargrav evaluation on the stan node.

Reads evaluation/pargrav/results.csv (written by job.sbatch) and writes:
  figures/scaling_10k.{pdf,png}, figures/scaling_1k.{pdf,png}
      time, speed-up and energy against the number of threads, one line per partitioner
  figures/grain.{pdf,png}
      time against the grain size with 64 threads, for both workloads
  summary.md   best configurations and full tables (mean of the repetitions)

Energy is package plus RAM energy. Usage: python3 evaluation/pargrav/plot.py (needs matplotlib)
"""

import csv
import statistics
from collections import defaultdict
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

HERE = Path(__file__).resolve().parent
FIGURES = HERE / "figures"
THREADS = [1, 2, 4, 8, 16, 32, 64, 128, 256]
PARTITIONERS = ["simple", "static", "auto"]
WORKLOADS = {"10k": "10K objects, 100 iterations", "1k": "1K objects, 500 iterations"}

SURFACE, TEXT, TEXT2, GRID = "#ffffff", "#0b0b0b", "#52514e", "#e4e3df"
STYLE = {  # first three slots of the validated categorical palette, plus marker shapes
    "simple": {"color": "#2a78d6", "marker": "o"},
    "static": {"color": "#eb6834", "marker": "s"},
    "auto": {"color": "#1baf7a", "marker": "^"},
}
plt.rcParams.update({
    "font.size": 8, "axes.titlesize": 9, "axes.titleweight": "bold", "axes.titlelocation": "left",
    "axes.edgecolor": GRID, "axes.labelcolor": TEXT2, "axes.titlecolor": TEXT,
    "xtick.color": TEXT2, "ytick.color": TEXT2, "xtick.major.size": 0, "ytick.major.size": 0,
    "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.6,
    "axes.spines.top": False, "axes.spines.right": False,
    "figure.facecolor": SURFACE, "axes.facecolor": SURFACE, "legend.frameon": False,
    "pdf.fonttype": 42,
})


def load():
    """Mean time, energy (package + RAM) and power per configuration."""
    runs = defaultdict(list)
    with open(HERE / "results.csv", newline="") as file:
        for row in csv.DictReader(file):
            key = (row["workload"], row["partitioner"], row["threads"], int(row["grain"]))
            seconds = float(row["seconds"])
            energy = float(row["energy_pkg_j"]) + float(row["energy_ram_j"])
            runs[key].append((seconds, energy, float(row["energy_pkg_j"]), float(row["energy_ram_j"])))
    stats = {}
    for key, values in runs.items():
        seconds = [v[0] for v in values]
        stats[key] = {
            "seconds": statistics.mean(seconds),
            "sd": statistics.stdev(seconds) if len(seconds) > 1 else 0.0,
            "energy": statistics.mean(v[1] for v in values),
            "pkg": statistics.mean(v[2] for v in values),
            "ram": statistics.mean(v[3] for v in values),
            "power": statistics.mean(v[1] / v[0] for v in values),
            "runs": len(values),
        }
    return stats


def line(ax, xs, ys, partitioner):
    style = STYLE[partitioner]
    ax.plot(xs, ys, color=style["color"], marker=style["marker"], linewidth=2, markersize=5,
            markeredgecolor=SURFACE, markeredgewidth=1.2, label=partitioner, zorder=3)


def scaling_figure(stats, workload, grain=1):
    fig, axes = plt.subplots(1, 3, figsize=(7.2, 2.5), constrained_layout=True)
    for partitioner in PARTITIONERS:
        points = [stats[(workload, partitioner, str(t), grain)] for t in THREADS]
        base = points[0]["seconds"]
        line(axes[0], THREADS, [p["seconds"] for p in points], partitioner)
        line(axes[1], THREADS, [base / p["seconds"] for p in points], partitioner)
        line(axes[2], THREADS, [p["energy"] for p in points], partitioner)
    axes[1].plot(THREADS[:7], THREADS[:7], color="#9a9893", linewidth=1, zorder=2)
    axes[1].annotate("ideal", (32, 32), xytext=(-4, 4), textcoords="offset points", ha="right",
                     color=TEXT2, fontsize=7)
    titles = [("Execution time", "seconds (log scale)"), ("Speed-up over 1 thread", "times faster"),
              ("Energy (package + RAM)", "joules")]
    for ax, (title, unit) in zip(axes, titles):
        ax.set_xscale("log", base=2)
        ax.set_xticks(THREADS[::2], [str(t) for t in THREADS[::2]])  # labels 1, 4, 16, 64, 256
        ax.set_xlabel("threads")
        ax.set_title(title)
        ax.set_ylabel(unit)
    axes[0].set_yscale("log")
    axes[1].set_ylim(0, max(64, axes[1].get_ylim()[1]))
    axes[2].set_ylim(bottom=0)
    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="outside upper right", ncol=3)
    fig.suptitle(f"{WORKLOADS[workload]}, grain size {grain}", x=0.01, ha="left", fontsize=9,
                 fontweight="bold", color=TEXT)
    save(fig, f"scaling_{workload}")


def grain_figure(stats, threads="64"):
    fig, axes = plt.subplots(1, 2, figsize=(7.2, 2.4), constrained_layout=True)
    for ax, workload in zip(axes, WORKLOADS):
        grains = sorted({k[3] for k in stats if k[0] == workload and k[1] != "default"})
        for partitioner in PARTITIONERS:
            line(ax, grains, [stats[(workload, partitioner, threads, g)]["seconds"] for g in grains],
                 partitioner)
        ax.set_xscale("log", base=2)
        ax.set_xticks(grains, [str(g) for g in grains])
        ax.set_xlabel("grain size (objects)")
        ax.set_ylabel("seconds")
        ax.set_ylim(bottom=0)
        ax.set_title(f"{WORKLOADS[workload]}, {threads} threads")
    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="outside upper right", ncol=3)
    save(fig, "grain")


def save(fig, name):
    FIGURES.mkdir(exist_ok=True)
    for extension in ("pdf", "png"):
        fig.savefig(FIGURES / f"{name}.{extension}", dpi=200)
    plt.close(fig)


def write_summary(stats):
    lines = ["# pargrav evaluation on stan (Xeon Gold 6330, 112 logical CPUs)", "",
             "Mean of the repetitions. Energy is package + RAM.", ""]
    for workload, title in WORKLOADS.items():
        chosen = stats[(workload, "auto", "64", 1)]
        tbb_default = stats[(workload, "default", "default", 0)]
        lines += [f"## {title}", "",
                  f"Chosen configuration (auto, 64 threads, grain 1): {chosen['seconds']:.3f} s, "
                  f"{chosen['energy']:.1f} J", "",
                  f"TBB's default (auto, all 112 logical CPUs, grain 1): "
                  f"{tbb_default['seconds']:.3f} s, {tbb_default['energy']:.1f} J", "",
                  "| Partitioner | Threads | Grain | Time (s) | SD (s) | Energy (J) | Power (W) |",
                  "|---|---:|---:|---:|---:|---:|---:|"]
        rows = sorted((k, v) for k, v in stats.items() if k[0] == workload and k[1] != "default")
        best = sorted(rows, key=lambda r: r[1]["seconds"])[:10]
        for (w, p, t, g), v in best:
            lines.append(f"| {p} | {t} | {g} | {v['seconds']:.3f} | {v['sd']:.3f} | "
                         f"{v['energy']:.1f} | {v['power']:.0f} |")
        lines += ["", f"Time (s) by threads with grain 1:", "",
                  "| Partitioner | " + " | ".join(str(t) for t in THREADS) + " |",
                  "|---|" + "---:|" * len(THREADS)]
        for p in PARTITIONERS:
            lines.append(f"| {p} | " + " | ".join(
                f"{stats[(workload, p, str(t), 1)]['seconds']:.3f}" for t in THREADS) + " |")
        lines.append("")
    (HERE / "summary.md").write_text("\n".join(lines) + "\n")


def main():
    stats = load()
    for workload in WORKLOADS:
        scaling_figure(stats, workload)
    grain_figure(stats)
    write_summary(stats)
    print(f"Figures in {FIGURES}, tables in {HERE / 'summary.md'}")


if __name__ == "__main__":
    main()
