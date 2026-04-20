"""Generate a mixed Erlangen traffic scenario.

This script creates one SUMO route file that contains:

1. Random background traffic on the official Erlangen network.
2. One fixed four-vehicle platoon with IDs car0..car3.

The background traffic is deterministic because we use a fixed random seed.
That gives the project two useful properties:

- "Random enough" to look like urban traffic.
- Reproducible, so NoComm / WithBSM / WithBSMAndEmergency compare on the same
  traffic demand.

The script does not depend on SUMO helper tools such as randomTrips.py or
duarouter. Instead, it parses the network directly, builds an edge graph, and
generates explicit edge-by-edge routes by BFS.
"""

from __future__ import annotations

import random
import xml.etree.ElementTree as ET
from collections import deque
from dataclasses import dataclass
from pathlib import Path


SCRIPT_DIR = Path(__file__).resolve().parent
NET_FILE = SCRIPT_DIR / "erlangen.net.xml"
ROUTE_FILE = SCRIPT_DIR / "erlangen_random_platoon.rou.xml"

SIM_END = 600.0
# 背景车数量直接决定城市路网里的总体交通密度。
# 之前 180 辆对 Erlangen 这种 2.5km 量级地图来说偏稀，四车 platoon 容易只遇到零散干扰。
# 这里提高到 420，让 platoon 更稳定地运行在已有随机车流中。
BACKGROUND_VEHICLE_COUNT = 420
MIN_ROUTE_HOPS = 8
MAX_ROUTE_HOPS = 45
SEED = 20260420

# Reuse the official Veins Erlangen demonstration route as the fixed platoon
# route. This keeps the platoon path valid and long enough to observe
# communication behavior in urban traffic.
PLATOON_ROUTE_EDGES = [
    "-39539626",
    "-5445204#2",
    "-5445204#1",
    "113939244#2",
    "-126606716",
    "23339459",
    "30405358#1",
    "85355912",
    "85355911#0",
    "85355911#1",
    "30405356",
    "5931612",
    "30350450#0",
    "30350450#1",
    "30350450#2",
    "4006702#0",
    "4006702#1",
    "4900043",
    "4900041#1",
]


@dataclass(frozen=True)
class EdgeInfo:
    edge_id: str
    lane_count: int


def lane_allows_passenger(lane_element: ET.Element) -> bool:
    """Return True when a lane can be used by normal passenger cars."""
    allow = lane_element.get("allow")
    disallow = lane_element.get("disallow")

    if allow:
        tokens = set(allow.split())
        return "passenger" in tokens or "all" in tokens

    if disallow:
        tokens = set(disallow.split())
        return "passenger" not in tokens and "all" not in tokens

    return True


def load_graph(net_file: Path) -> tuple[dict[str, EdgeInfo], dict[str, list[str]]]:
    """Parse erlangen.net.xml and build an adjacency graph on drivable edges."""
    tree = ET.parse(net_file)
    root = tree.getroot()

    edges: dict[str, EdgeInfo] = {}
    adjacency: dict[str, list[str]] = {}

    for edge in root.findall("edge"):
        edge_id = edge.get("id", "")
        if not edge_id or edge_id.startswith(":"):
            continue
        if edge.get("function"):
            continue

        lanes = edge.findall("lane")
        if not lanes:
            continue
        if not any(lane_allows_passenger(lane) for lane in lanes):
            continue

        edges[edge_id] = EdgeInfo(edge_id=edge_id, lane_count=len(lanes))
        adjacency[edge_id] = []

    for connection in root.findall("connection"):
        source = connection.get("from")
        target = connection.get("to")
        if source in edges and target in edges:
            adjacency[source].append(target)

    return edges, adjacency


def bfs_tree(source: str, adjacency: dict[str, list[str]]) -> tuple[dict[str, str | None], dict[str, int]]:
    """Return predecessor map and hop distance map from one source edge."""
    predecessor: dict[str, str | None] = {source: None}
    hops: dict[str, int] = {source: 0}
    queue: deque[str] = deque([source])

    while queue:
        current = queue.popleft()
        for nxt in adjacency.get(current, []):
            if nxt in predecessor:
                continue
            predecessor[nxt] = current
            hops[nxt] = hops[current] + 1
            queue.append(nxt)

    return predecessor, hops


def reconstruct_path(target: str, predecessor: dict[str, str | None]) -> list[str]:
    """Reconstruct a BFS path from predecessor links."""
    path = [target]
    while predecessor[path[-1]] is not None:
        path.append(predecessor[path[-1]])  # type: ignore[index]
    path.reverse()
    return path


def generate_background_routes(edges: dict[str, EdgeInfo], adjacency: dict[str, list[str]]) -> list[tuple[float, list[str]]]:
    """Generate random but reachable explicit routes for background traffic."""
    rng = random.Random(SEED)
    edge_ids = [edge_id for edge_id, neighbors in adjacency.items() if neighbors]
    routes: list[tuple[float, list[str]]] = []

    while len(routes) < BACKGROUND_VEHICLE_COUNT:
        source = rng.choice(edge_ids)
        predecessor, hops = bfs_tree(source, adjacency)

        candidates = [
            edge_id
            for edge_id, hop_count in hops.items()
            if MIN_ROUTE_HOPS <= hop_count <= MAX_ROUTE_HOPS
        ]
        if not candidates:
            continue

        target = rng.choice(candidates)
        route_edges = reconstruct_path(target, predecessor)
        depart_time = rng.uniform(0.0, SIM_END - 60.0)
        routes.append((depart_time, route_edges))

    routes.sort(key=lambda item: item[0])
    return routes


def build_route_xml(background_routes: list[tuple[float, list[str]]]) -> str:
    """Render the final SUMO route XML as UTF-8 text."""
    lines: list[str] = []
    lines.append('<?xml version="1.0" encoding="UTF-8"?>')
    lines.append("<routes>")
    lines.append('    <vType id="bgCar" accel="2.6" decel="4.5" sigma="0.5" length="5.0" minGap="2.5" maxSpeed="14" color="0.8,0.8,0.8"/>')
    lines.append('    <vType id="platoonCar" accel="3.2" decel="4.5" sigma="0.1" length="5.0" minGap="1.5" maxSpeed="16" color="1,0.2,0.2" lcStrategic="0" lcCooperative="0" lcSpeedGain="0" lcKeepRight="0"/>')
    lines.append(f'    <route id="platoonRoute" edges="{" ".join(PLATOON_ROUTE_EDGES)}"/>')
    lines.append("")
    route_lines: list[str] = []
    vehicle_rows: list[tuple[float, str]] = []

    for index, (depart_time, route_edges) in enumerate(background_routes):
        route_id = f"bgRoute{index:04d}"
        vehicle_id = f"bg{index:04d}"
        route_lines.append(f'    <route id="{route_id}" edges="{" ".join(route_edges)}"/>')
        vehicle_rows.append(
            (
                depart_time,
                f'    <vehicle id="{vehicle_id}" type="bgCar" route="{route_id}" '
                f'depart="{depart_time:.2f}" departLane="free" departSpeed="max"/>',
            )
        )

    lines.extend(route_lines)
    lines.append("")

    # platoon 不再在 50s 左右过早入场，而是推迟到 120s 以后。
    # 这样背景交通已经积累起来，四车车队会更明显地受到城市随机车流影响。
    platoon_departures = [120.0, 120.8, 121.6, 122.4]
    for index, depart_time in enumerate(platoon_departures):
        vehicle_rows.append(
            (
                depart_time,
                f'    <vehicle id="car{index}" type="platoonCar" route="platoonRoute" '
                f'depart="{depart_time:.1f}" departLane="best" departSpeed="max"/>',
            )
        )

    for _, vehicle_line in sorted(vehicle_rows, key=lambda item: item[0]):
        lines.append(vehicle_line)

    lines.append("</routes>")
    lines.append("")
    return "\n".join(lines)


def main() -> int:
    edges, adjacency = load_graph(NET_FILE)
    background_routes = generate_background_routes(edges, adjacency)
    ROUTE_FILE.write_text(build_route_xml(background_routes), encoding="utf-8")
    print(f"Wrote {ROUTE_FILE}")
    print(f"Background vehicles: {len(background_routes)}")
    print("Platoon vehicles: 4")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
