from __future__ import annotations

import argparse
import csv
import statistics
import sys
from collections import defaultdict
from pathlib import Path


CONFIGS = ("NoComm", "WithBSM", "WithBSMAndEmergency")
PREFERRED_PLATOON_ORDER = ("car0", "car1", "car2", "car3")

STYLE_BY_CONFIG = {
    "NoComm": {"color": "#1f77b4", "linestyle": "-", "linewidth": 1.8, "zorder": 1, "alpha": 0.95},
    "WithBSM": {"color": "#ff7f0e", "linestyle": "--", "linewidth": 2.2, "zorder": 3, "alpha": 0.95},
    "WithBSMAndEmergency": {"color": "#2ca02c", "linestyle": "-", "linewidth": 1.8, "zorder": 2, "alpha": 0.88},
}

SUMMARY_SCALAR_NAMES = {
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


def split_series(cell: str) -> list[float]:
    if cell is None:
        return []
    text = cell.strip().replace(";", " ").replace(",", " ")
    if not text:
        return []
    values: list[float] = []
    for token in text.split():
        try:
            values.append(float(token))
        except ValueError:
            continue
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


def ordered_vehicle_names(vectors_by_config: dict[str, dict[str, list[tuple[float, float]]]], prefix: str) -> list[str]:
    found = {
        extract_vehicle_suffix(name)
        for config_vectors in vectors_by_config.values()
        for name in config_vectors
        if name.startswith(prefix)
    }
    ordered = [name for name in PREFERRED_PLATOON_ORDER if name in found]
    tail = sorted(name for name in found if name not in ordered)
    return ordered + tail


def write_scalar_summary(output_path: Path, scalar_rows_by_config: dict[str, list[dict[str, str]]]) -> None:
    output_path.parent.mkdir(parents=True, exist_ok=True)
    with output_path.open("w", encoding="utf-8", newline="") as handle:
        writer = csv.writer(handle)
        writer.writerow(["config", "module", "name", "value"])
        for config_name, rows in scalar_rows_by_config.items():
            for row in rows:
                name = row.get("name", "")
                if name not in SUMMARY_SCALAR_NAMES:
                    continue
                writer.writerow([config_name, row.get("module", ""), name, row.get("value", "")])


def build_metric_kpis(vectors_by_config: dict[str, dict[str, list[tuple[float, float]]]]) -> list[list[str]]:
    rows: list[list[str]] = [["config", "vehicle", "metric", "statistic", "value"]]

    for config_name, vectors in vectors_by_config.items():
        for prefix, stats in {
            "gap_": ("min", "mean"),
            "speed_": ("min", "max", "mean"),
            "acceleration_": ("min", "max", "mean_abs"),
            "emergencyLatency_": ("min", "max", "mean"),
        }.items():
            for vehicle_name in ordered_vehicle_names({config_name: vectors}, prefix):
                series_name = f"{prefix}{vehicle_name}"
                values = [value for _, value in vectors.get(series_name, [])]
                if not values:
                    continue
                if "min" in stats:
                    rows.append([config_name, vehicle_name, prefix.rstrip("_"), "min", f"{min(values):.6f}"])
                if "max" in stats:
                    rows.append([config_name, vehicle_name, prefix.rstrip("_"), "max", f"{max(values):.6f}"])
                if "mean" in stats:
                    rows.append([config_name, vehicle_name, prefix.rstrip("_"), "mean", f"{statistics.fmean(values):.6f}"])
                if "mean_abs" in stats:
                    rows.append([config_name, vehicle_name, prefix.rstrip("_"), "mean_abs", f"{statistics.fmean(abs(v) for v in values):.6f}"])

    return rows


def write_metric_kpis(output_path: Path, vectors_by_config: dict[str, dict[str, list[tuple[float, float]]]]) -> None:
    output_path.parent.mkdir(parents=True, exist_ok=True)
    rows = build_metric_kpis(vectors_by_config)
    with output_path.open("w", encoding="utf-8", newline="") as handle:
        writer = csv.writer(handle)
        writer.writerows(rows)


def filter_window(series: list[tuple[float, float]], x_min: float | None, x_max: float | None) -> list[tuple[float, float]]:
    if x_min is None and x_max is None:
        return series
    return [(t, v) for t, v in series if (x_min is None or t >= x_min) and (x_max is None or t <= x_max)]


def plot_metric(
    prefix: str,
    title: str,
    ylabel: str,
    vectors_by_config: dict[str, dict[str, list[tuple[float, float]]]],
    output_path: Path,
    x_min: float | None = None,
    x_max: float | None = None,
) -> None:
    import matplotlib.pyplot as plt

    vehicle_names = ordered_vehicle_names(vectors_by_config, prefix)
    if not vehicle_names:
        return

    fig, axes = plt.subplots(len(vehicle_names), 1, figsize=(11, 3.2 * len(vehicle_names)), sharex=True)
    if len(vehicle_names) == 1:
        axes = [axes]

    for axis, vehicle_name in zip(axes, vehicle_names):
        plotted = False
        for config_name in CONFIGS:
            config_vectors = vectors_by_config.get(config_name, {})
            series_name = f"{prefix}{vehicle_name}"
            series = filter_window(config_vectors.get(series_name, []), x_min, x_max)
            if not series:
                continue
            axis.plot(
                [item[0] for item in series],
                [item[1] for item in series],
                label=config_name,
                **STYLE_BY_CONFIG[config_name],
            )
            plotted = True
        axis.set_title(vehicle_name)
        axis.set_ylabel(ylabel)
        axis.grid(True)
        if plotted:
            axis.legend()
        if x_min is not None and x_max is not None:
            axis.set_xlim(x_min, x_max)

    axes[-1].set_xlabel("time (s)")
    fig.suptitle(title)
    fig.tight_layout()
    output_path.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(output_path, dpi=150)
    plt.close(fig)


def plot_emergency_latency(vectors_by_config: dict[str, dict[str, list[tuple[float, float]]]], output_path: Path) -> list[float]:
    import matplotlib.pyplot as plt

    config_vectors = vectors_by_config.get("WithBSMAndEmergency", {})
    names = [name for name in config_vectors if name.startswith("emergencyLatency_")]
    if not names:
        return []

    fig, ax = plt.subplots(figsize=(10, 5))
    event_times: list[float] = []
    for name in sorted(names):
        series = config_vectors.get(name, [])
        if not series:
            continue
        times = [item[0] for item in series]
        values = [item[1] for item in series]
        event_times.extend(times)
        ax.scatter(times, values, label=extract_vehicle_suffix(name), s=36)

    ax.set_title("Emergency Message Latency")
    ax.set_xlabel("time (s)")
    ax.set_ylabel("latency (s)")
    ax.grid(True)
    ax.legend()
    fig.tight_layout()
    output_path.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(output_path, dpi=150)
    plt.close(fig)

    event_times.sort()
    unique_times: list[float] = []
    for time_value in event_times:
        if not unique_times or abs(time_value - unique_times[-1]) > 1.0:
            unique_times.append(time_value)
    return unique_times


def plot_event_windows(vectors_by_config: dict[str, dict[str, list[tuple[float, float]]]], output_dir: Path, event_times: list[float]) -> None:
    for index, event_time in enumerate(event_times, start=1):
        start = max(0.0, event_time - 20.0)
        end = event_time + 30.0
        plot_metric(
            "gap_",
            f"Gap Around Emergency Event {index}",
            "gap (m)",
            vectors_by_config,
            output_dir / f"gap_event_{index}.png",
            x_min=start,
            x_max=end,
        )
        plot_metric(
            "speed_",
            f"Speed Around Emergency Event {index}",
            "speed (m/s)",
            vectors_by_config,
            output_dir / f"speed_event_{index}.png",
            x_min=start,
            x_max=end,
        )
        plot_metric(
            "acceleration_",
            f"Acceleration Around Emergency Event {index}",
            "acceleration (m/s^2)",
            vectors_by_config,
            output_dir / f"acceleration_event_{index}.png",
            x_min=start,
            x_max=end,
        )


def main() -> int:
    parser = argparse.ArgumentParser(description="Plot Erlangen random-traffic platoon experiment results from exported CSV files.")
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

    vectors_by_config = {
        config_name: parse_vector_csv(export_root / f"{config_name}_vectors.csv")
        for config_name in CONFIGS
    }
    scalar_rows_by_config = {
        config_name: parse_scalar_csv(export_root / f"{config_name}_scalars.csv")
        for config_name in CONFIGS
    }

    write_scalar_summary(plot_root / "summary_scalars.csv", scalar_rows_by_config)
    write_metric_kpis(plot_root / "platoon_kpis.csv", vectors_by_config)

    plot_metric("gap_", "Gap Comparison", "gap (m)", vectors_by_config, plot_root / "gap_comparison.png")
    plot_metric("speed_", "Speed Comparison", "speed (m/s)", vectors_by_config, plot_root / "speed_comparison.png")
    plot_metric("acceleration_", "Acceleration Comparison", "acceleration (m/s^2)", vectors_by_config, plot_root / "acceleration_comparison.png")

    event_times = plot_emergency_latency(vectors_by_config, plot_root / "emergency_latency.png")
    if event_times:
        plot_event_windows(vectors_by_config, plot_root, event_times)

    print(f"Plots written to: {plot_root}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
