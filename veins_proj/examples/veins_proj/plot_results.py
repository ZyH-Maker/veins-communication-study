from __future__ import annotations

import argparse
import csv
import math
import sys
from collections import defaultdict
from pathlib import Path


CONFIGS = ("NoComm", "WithBSM", "WithBSMAndEmergency")

STYLE_BY_CONFIG = {
    "NoComm": {"color": "#1f77b4", "linestyle": "-", "linewidth": 1.6, "zorder": 1, "alpha": 0.95},
    "WithBSM": {"color": "#ff7f0e", "linestyle": "--", "linewidth": 2.0, "zorder": 3, "alpha": 0.95},
    "WithBSMAndEmergency": {"color": "#2ca02c", "linestyle": "-", "linewidth": 1.8, "zorder": 2, "alpha": 0.85},
}


def split_series(cell: str) -> list[float]:
    if cell is None:
        return []
    text = cell.strip().replace(";", " ").replace(",", " ")
    if not text:
        return []
    values = []
    for token in text.split():
        try:
            values.append(float(token))
        except ValueError:
            pass
    return values


def parse_vector_csv(path: Path) -> dict[str, list[tuple[float, float]]]:
    result: dict[str, list[tuple[float, float]]] = defaultdict(list)
    if not path.exists():
        return result

    with path.open("r", encoding="utf-8-sig", newline="") as handle:
        reader = csv.DictReader(handle)
        for row in reader:
            name = row.get("name") or row.get("vector") or row.get("vectorName")
            if not name:
                continue

            times = split_series(row.get("vectime") or row.get("time") or row.get("x"))
            values = split_series(row.get("vecvalue") or row.get("value") or row.get("y"))

            if times and values and len(times) == len(values):
                result[name].extend(zip(times, values))
                continue

            time_text = row.get("time")
            value_text = row.get("value")
            if time_text is not None and value_text is not None:
                try:
                    result[name].append((float(time_text), float(value_text)))
                except ValueError:
                    pass

    for name in result:
        result[name].sort(key=lambda item: item[0])
    return result


def parse_scalar_csv(path: Path) -> list[dict[str, str]]:
    if not path.exists():
        return []

    with path.open("r", encoding="utf-8-sig", newline="") as handle:
        return list(csv.DictReader(handle))


def extract_vehicle_suffix(name: str) -> str:
    return name.split("_", 1)[1] if "_" in name else name


def write_summary_csv(output_path: Path, scalar_rows_by_config: dict[str, list[dict[str, str]]]) -> None:
    interesting = {
        "statusMessagesSent",
        "statusMessagesReceived",
        "emergencyWarningsSent",
        "emergencyWarningsReceived",
        "meanEmergencyLatency",
        "SentPackets",
        "ReceivedBroadcasts",
        "TotalLostPackets",
        "SNIRLostPackets",
    }

    output_path.parent.mkdir(parents=True, exist_ok=True)
    with output_path.open("w", encoding="utf-8", newline="") as handle:
        writer = csv.writer(handle)
        writer.writerow(["config", "module", "name", "value"])
        for config_name, rows in scalar_rows_by_config.items():
            for row in rows:
                name = row.get("name", "")
                if name not in interesting:
                    continue
                writer.writerow([config_name, row.get("module", ""), name, row.get("value", "")])


def plot_metric(prefix: str, title: str, ylabel: str, vectors_by_config: dict[str, dict[str, list[tuple[float, float]]]], output_dir: Path) -> None:
    import matplotlib.pyplot as plt

    vehicle_names = sorted(
        {
            extract_vehicle_suffix(name)
            for config_vectors in vectors_by_config.values()
            for name in config_vectors.keys()
            if name.startswith(prefix)
        }
    )
    if not vehicle_names:
        return

    fig, axes = plt.subplots(len(vehicle_names), 1, figsize=(10, 3 * len(vehicle_names)), sharex=True)
    if len(vehicle_names) == 1:
        axes = [axes]

    for axis, vehicle_name in zip(axes, vehicle_names):
        plotted = False
        for config_name, config_vectors in vectors_by_config.items():
            series_name = f"{prefix}{vehicle_name}"
            series = config_vectors.get(series_name, [])
            if not series:
                continue
            times = [item[0] for item in series]
            values = [item[1] for item in series]
            axis.plot(times, values, label=config_name, **STYLE_BY_CONFIG.get(config_name, {}))
            plotted = True
        axis.set_title(vehicle_name)
        axis.set_ylabel(ylabel)
        axis.grid(True)
        if plotted:
            axis.legend()

    axes[-1].set_xlabel("time (s)")
    fig.suptitle(title)
    fig.tight_layout()
    output_dir.mkdir(parents=True, exist_ok=True)
    fig.savefig(output_dir / f"{prefix.rstrip('_')}_comparison.png", dpi=150)
    plt.close(fig)


def plot_metric_zoom(
    prefix: str,
    title: str,
    ylabel: str,
    vectors_by_config: dict[str, dict[str, list[tuple[float, float]]]],
    output_dir: Path,
    x_min: float,
    x_max: float,
) -> None:
    import matplotlib.pyplot as plt

    vehicle_names = sorted(
        {
            extract_vehicle_suffix(name)
            for config_vectors in vectors_by_config.values()
            for name in config_vectors.keys()
            if name.startswith(prefix)
        }
    )
    if not vehicle_names:
        return

    fig, axes = plt.subplots(len(vehicle_names), 1, figsize=(10, 3 * len(vehicle_names)), sharex=True)
    if len(vehicle_names) == 1:
        axes = [axes]

    for axis, vehicle_name in zip(axes, vehicle_names):
        plotted = False
        for config_name, config_vectors in vectors_by_config.items():
            series_name = f"{prefix}{vehicle_name}"
            series = [(t, v) for t, v in config_vectors.get(series_name, []) if x_min <= t <= x_max]
            if not series:
                continue
            times = [item[0] for item in series]
            values = [item[1] for item in series]
            axis.plot(times, values, label=config_name, **STYLE_BY_CONFIG.get(config_name, {}))
            plotted = True
        axis.set_title(vehicle_name)
        axis.set_ylabel(ylabel)
        axis.set_xlim(x_min, x_max)
        axis.grid(True)
        if plotted:
            axis.legend()

    axes[-1].set_xlabel("time (s)")
    fig.suptitle(title)
    fig.tight_layout()
    output_dir.mkdir(parents=True, exist_ok=True)
    fig.savefig(output_dir / f"{prefix.rstrip('_')}_zoom.png", dpi=150)
    plt.close(fig)


def plot_emergency_latency(vectors_by_config: dict[str, dict[str, list[tuple[float, float]]]], output_dir: Path) -> None:
    import matplotlib.pyplot as plt

    config_vectors = vectors_by_config.get("WithBSMAndEmergency", {})
    names = sorted(name for name in config_vectors if name.startswith("emergencyLatency_"))
    if not names:
        return

    fig, ax = plt.subplots(figsize=(10, 5))
    for name in names:
        series = config_vectors.get(name, [])
        if not series:
            continue
        times = [item[0] for item in series]
        values = [item[1] for item in series]
        ax.scatter(times, values, label=extract_vehicle_suffix(name))

    ax.set_title("Emergency Message Latency in WithBSMAndEmergency")
    ax.set_xlabel("time (s)")
    ax.set_ylabel("latency (s)")
    ax.grid(True)
    ax.legend()
    fig.tight_layout()
    output_dir.mkdir(parents=True, exist_ok=True)
    fig.savefig(output_dir / "emergency_latency.png", dpi=150)
    plt.close(fig)


def main() -> int:
    parser = argparse.ArgumentParser(description="Plot platoon experiment results from exported CSV files.")
    parser.add_argument("--export-root", default="analysis/export", help="Directory containing exported CSV files.")
    parser.add_argument("--plot-root", default="analysis/plots", help="Directory to store generated PNG files.")
    args = parser.parse_args()

    try:
        import matplotlib  # noqa: F401
    except ImportError:
        print("matplotlib is required for plotting. Install it with: pip install matplotlib", file=sys.stderr)
        return 1

    export_root = Path(args.export_root).resolve()
    plot_root = Path(args.plot_root).resolve()

    vectors_by_config = {}
    scalar_rows_by_config = {}
    for config_name in CONFIGS:
        vectors_by_config[config_name] = parse_vector_csv(export_root / f"{config_name}_vectors.csv")
        scalar_rows_by_config[config_name] = parse_scalar_csv(export_root / f"{config_name}_scalars.csv")

    summary_csv = plot_root / "summary.csv"
    write_summary_csv(summary_csv, scalar_rows_by_config)

    plot_metric("gap_", "Gap Comparison", "gap (m)", vectors_by_config, plot_root)
    plot_metric("speed_", "Speed Comparison", "speed (m/s)", vectors_by_config, plot_root)
    plot_metric("acceleration_", "Acceleration Comparison", "acceleration (m/s^2)", vectors_by_config, plot_root)
    plot_metric_zoom("gap_", "Gap Comparison (Event Window)", "gap (m)", vectors_by_config, plot_root, 30, 220)
    plot_metric_zoom("speed_", "Speed Comparison (Event Window)", "speed (m/s)", vectors_by_config, plot_root, 30, 220)
    plot_metric_zoom("acceleration_", "Acceleration Comparison (Event Window)", "acceleration (m/s^2)", vectors_by_config, plot_root, 30, 220)
    plot_emergency_latency(vectors_by_config, plot_root)

    print(f"Plots written to: {plot_root}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
