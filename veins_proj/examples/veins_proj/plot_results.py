from __future__ import annotations

import argparse
import csv
import sys
from collections import defaultdict
from pathlib import Path


csv.field_size_limit(sys.maxsize)

CONFIGS = ("NoComm", "WithBSM")
VEHICLES = ("car0", "car1", "car2", "car3", "car4")
FOLLOWERS = ("car1", "car2", "car3", "car4")

LINE_COLOR_BY_CONFIG = {
    "NoComm": "#1f77b4",
    "WithBSM": "#ff7f0e",
}

LINE_COLOR_BY_VEHICLE = {
    "car0": "#1f77b4",
    "car1": "#ff7f0e",
    "car2": "#2ca02c",
    "car3": "#d62728",
    "car4": "#9467bd",
}


def split_series(cell: str | None) -> list[float]:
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
            pass
    return values


def parse_vector_csv(path: Path) -> dict[str, list[tuple[float, float]]]:
    """Read vectors exported by either CSV-V or CSV-R scavetool formats."""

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


def scalar_value(rows: list[dict[str, str]], module: str, name: str) -> float | None:
    for row in rows:
        row_module = row.get("module") or row.get("Module")
        row_name = row.get("name") or row.get("Name")
        row_value = row.get("value") or row.get("Value") or row.get("")

        if row_module != module:
            continue
        if row_name != name:
            continue
        try:
            return float(row_value or "")
        except ValueError:
            return None
    return None


def module_for_vehicle(rows: list[dict[str, str]], vehicle_id: str) -> str:
    vehicle_index = vehicle_id.replace("car", "")
    expected_fragment = f"node[{vehicle_index}].appl"

    for row in rows:
        module = row.get("module") or row.get("Module") or ""
        if expected_fragment in module:
            return module

    return ""


def transition_times(max_time: float) -> list[tuple[float, str]]:
    boundaries = [
        (10, "accel +0.125"),
        (42, "steady"),
        (52, "decel -0.125"),
        (84, "steady"),
        (94, "accel +0.25"),
        (110, "steady"),
        (125, "decel -0.25"),
        (141, "steady"),
        (151, "accel +0.5"),
        (159, "steady"),
        (179, "decel -0.5"),
        (187, "steady"),
        (197, "accel +1.0"),
        (201, "steady"),
        (221, "decel -1.0"),
        (225, "steady"),
    ]
    return [(time, label) for time, label in boundaries if 0 <= time <= max_time]


def add_transition_lines(ax, max_time: float) -> None:
    for time, _label in transition_times(max_time):
        ax.axvline(time, color="red", linestyle="--", linewidth=0.9, alpha=0.75)


def configure_time_axis(ax, max_time: float) -> None:
    import matplotlib.ticker as ticker

    ax.set_xlim(left=0, right=max_time)
    ax.xaxis.set_major_locator(ticker.MultipleLocator(10))
    ax.xaxis.set_minor_locator(ticker.MultipleLocator(5))
    ax.grid(True, which="major", linewidth=0.7, alpha=0.55)
    ax.grid(True, which="minor", linewidth=0.35, alpha=0.28)


def plot_single_series(
    config_name: str,
    series_name: str,
    title: str,
    ylabel: str,
    vectors: dict[str, list[tuple[float, float]]],
    output_path: Path,
) -> None:
    import matplotlib.pyplot as plt

    series = vectors.get(series_name, [])
    if not series:
        return

    times = [item[0] for item in series]
    values = [item[1] for item in series]
    max_time = max(times)

    fig, ax = plt.subplots(figsize=(12, 5))
    ax.plot(
        times,
        values,
        color=LINE_COLOR_BY_CONFIG.get(config_name, "#1f77b4"),
        linewidth=1.6,
        label=config_name,
    )

    add_transition_lines(ax, max_time)
    configure_time_axis(ax, max_time)

    ax.set_title(title)
    ax.set_xlabel("time (s)")
    ax.set_ylabel(ylabel)
    ax.legend()

    fig.tight_layout()
    output_path.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(output_path, dpi=160)
    plt.close(fig)


def plot_combined_series(
    config_name: str,
    series_prefix: str,
    vehicle_ids: tuple[str, ...],
    title: str,
    ylabel: str,
    vectors: dict[str, list[tuple[float, float]]],
    output_path: Path,
    ylim: tuple[float, float] | None = None,
) -> None:
    import matplotlib.pyplot as plt

    series_by_vehicle = {
        vehicle_id: vectors.get(f"{series_prefix}_{vehicle_id}", [])
        for vehicle_id in vehicle_ids
    }
    series_by_vehicle = {
        vehicle_id: series
        for vehicle_id, series in series_by_vehicle.items()
        if series
    }
    if not series_by_vehicle:
        return

    max_time = max(max(time for time, _value in series) for series in series_by_vehicle.values())

    fig, ax = plt.subplots(figsize=(10, 6))
    for vehicle_id, series in series_by_vehicle.items():
        times = [item[0] for item in series]
        values = [item[1] for item in series]
        ax.plot(
            times,
            values,
            color=LINE_COLOR_BY_VEHICLE.get(vehicle_id),
            linewidth=0.9,
            label=vehicle_id,
        )

    add_transition_lines(ax, max_time)
    configure_time_axis(ax, max_time)

    if ylim is not None:
        ax.set_ylim(*ylim)
    ax.set_title(title)
    ax.set_xlabel("Time (s)")
    ax.set_ylabel(ylabel)
    ax.legend()

    fig.tight_layout()
    output_path.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(output_path, dpi=180)
    plt.close(fig)


def write_bsm_report(
    output_path: Path,
    vectors_by_config: dict[str, dict[str, list[tuple[float, float]]]],
    scalar_rows_by_config: dict[str, list[dict[str, str]]],
) -> None:
    lines: list[str] = []
    lines.append("BSM communication report")
    lines.append("========================")
    lines.append("")
    lines.append("Packet loss format: lost/expected (percentage).")
    lines.append("Packet loss times are detection times, not the original transmit times of lost packets.")
    lines.append("")

    for config_name in CONFIGS:
        lines.append(f"[{config_name}]")

        if config_name == "NoComm":
            lines.append("No BSM is sent in this configuration.")
            lines.append("")
            continue

        vectors = vectors_by_config.get(config_name, {})
        scalar_rows = scalar_rows_by_config.get(config_name, [])

        for vehicle_id in VEHICLES:
            module = module_for_vehicle(scalar_rows, vehicle_id)

            sent = scalar_value(scalar_rows, module, "statusMessagesSent") if module else None
            received = scalar_value(scalar_rows, module, "statusMessagesReceived") if module else None
            lost = scalar_value(scalar_rows, module, "statusPacketLossCount") if module else None
            mean_latency = scalar_value(scalar_rows, module, "meanStatusLatency") if module else None

            latency_series = vectors.get(f"statusLatency_{vehicle_id}", [])
            loss_series = vectors.get(f"statusPacketLoss_{vehicle_id}", [])

            received_i = int(received) if received is not None else len(latency_series)
            lost_i = int(lost) if lost is not None else len(loss_series)
            expected_i = received_i + lost_i
            loss_rate_text = "N/A"
            if expected_i > 0:
                loss_rate_text = f"{lost_i}/{expected_i} ({lost_i / expected_i:.2%})"

            loss_times = ", ".join(f"{time:.3f}s" for time, _value in loss_series)
            if not loss_times:
                loss_times = "none"

            if mean_latency is None and latency_series:
                mean_latency = sum(value for _time, value in latency_series) / len(latency_series)

            latency_text = "N/A" if mean_latency is None else f"{mean_latency:.9f}s"
            sent_text = "N/A" if sent is None else str(int(sent))

            lines.append(f"- {vehicle_id}")
            lines.append(f"  sent: {sent_text}")
            lines.append(f"  received: {received_i}")
            lines.append(f"  packet_loss: {loss_rate_text}")
            lines.append(f"  packet_loss_detection_times: {loss_times}")
            lines.append(f"  mean_latency: {latency_text}")

        lines.append("")

    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_text("\n".join(lines), encoding="utf-8")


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

    vectors_by_config: dict[str, dict[str, list[tuple[float, float]]]] = {}
    scalar_rows_by_config: dict[str, list[dict[str, str]]] = {}

    for config_name in CONFIGS:
        vectors_by_config[config_name] = parse_vector_csv(export_root / f"{config_name}_vectors.csv")
        scalar_rows_by_config[config_name] = parse_scalar_csv(export_root / f"{config_name}_scalars.csv")

    for config_name in CONFIGS:
        vectors = vectors_by_config.get(config_name, {})
        config_plot_root = plot_root / config_name

        plot_combined_series(
            config_name,
            "speed",
            VEHICLES,
            f"{config_name} platoon speed",
            "Speed (m/s)",
            vectors,
            config_plot_root / "cacc_speed.png",
            ylim=(24.5, 30.5),
        )

        plot_combined_series(
            config_name,
            "acceleration",
            VEHICLES,
            f"{config_name} platoon commanded acceleration",
            "Acceleration (m/s^2)",
            vectors,
            config_plot_root / "cacc_acceleration.png",
            ylim=(-1.5, 1.5),
        )

        plot_combined_series(
            config_name,
            "gap",
            FOLLOWERS,
            f"{config_name} follower net spacing",
            "Net spacing (m)",
            vectors,
            config_plot_root / "cacc_spacing.png",
        )

        plot_combined_series(
            config_name,
            "spacingError",
            FOLLOWERS,
            f"{config_name} follower spacing error",
            "Spacing error (m)",
            vectors,
            config_plot_root / "cacc_spacing_error.png",
        )

        for vehicle_id in VEHICLES:
            plot_single_series(
                config_name,
                f"speed_{vehicle_id}",
                f"{config_name} speed of {vehicle_id}",
                "speed (m/s)",
                vectors,
                config_plot_root / f"speed_{vehicle_id}.png",
            )

        for vehicle_id in FOLLOWERS:
            plot_single_series(
                config_name,
                f"gap_{vehicle_id}",
                f"{config_name} gap in front of {vehicle_id}",
                "gap (m)",
                vectors,
                config_plot_root / f"gap_{vehicle_id}.png",
            )

        for vehicle_id in VEHICLES:
            plot_single_series(
                config_name,
                f"acceleration_{vehicle_id}",
                f"{config_name} acceleration of {vehicle_id}",
                "acceleration (m/s^2)",
                vectors,
                config_plot_root / f"acceleration_{vehicle_id}.png",
            )

    write_bsm_report(plot_root / "bsm_communication_report.txt", vectors_by_config, scalar_rows_by_config)

    print(f"Plots written to: {plot_root}")
    print(f"BSM report written to: {plot_root / 'bsm_communication_report.txt'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
