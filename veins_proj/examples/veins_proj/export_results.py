from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
from pathlib import Path


CONFIGS = ("NoComm", "WithBSM", "WithBSMAndEmergency")


def find_scavetool() -> str:
    for candidate in ("opp_scavetool", "scavetool", "opp_scavetool.exe", "scavetool.exe"):
        resolved = shutil.which(candidate)
        if resolved:
            return resolved
    raise FileNotFoundError("Cannot find opp_scavetool/scavetool in PATH.")


def run_export(scavetool: str, exporter: str, output: Path, input_files: list[Path]) -> bool:
    cmd = [scavetool, "export", "-F", exporter, "-o", str(output), *map(str, input_files)]
    completed = subprocess.run(cmd, check=False)
    return completed.returncode == 0


def export_one(scavetool: str, config_name: str, results_root: Path, export_root: Path) -> None:
    sca_files = sorted(path for path in results_root.rglob("*.sca") if path.stem.startswith(config_name))
    vec_files = sorted(path for path in results_root.rglob("*.vec") if path.stem.startswith(config_name))

    if not sca_files and not vec_files:
        raise FileNotFoundError(f"No .sca/.vec files found for config {config_name} under {results_root}")

    export_root.mkdir(parents=True, exist_ok=True)

    if sca_files:
        scalar_output = export_root / f"{config_name}_scalars.csv"
        if not run_export(scavetool, "CSV-S", scalar_output, sca_files):
            raise RuntimeError("opp_scavetool failed to export scalar CSV with exporter CSV-S")

    if vec_files:
        vector_output = export_root / f"{config_name}_vectors.csv"
        if not run_export(scavetool, "CSV-V", vector_output, vec_files):
            if not run_export(scavetool, "CSV-R", vector_output, vec_files):
                raise RuntimeError("opp_scavetool failed to export vector CSV with exporters CSV-V and CSV-R")


def main() -> int:
    parser = argparse.ArgumentParser(description="Export OMNeT++ results to CSV for all platoon experiment configs.")
    parser.add_argument("--results-root", default="results", help="Directory containing OMNeT++ .sca/.vec result files.")
    parser.add_argument("--export-root", default="analysis/export", help="Directory to write CSV files into.")
    args = parser.parse_args()

    results_root = Path(args.results_root).resolve()
    export_root = Path(args.export_root).resolve()

    scavetool = find_scavetool()
    for config_name in CONFIGS:
        export_one(scavetool, config_name, results_root, export_root)

    print(f"Export finished. CSV files are in: {export_root}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
