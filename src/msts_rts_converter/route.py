"""Readers for route-side SIMISA databases used by RTS routes."""
from __future__ import annotations
from .simisa import Node, find_all


def _scalar(node: Node | None):
    return node.scalar() if node else None


def inspect_rtsdb(nodes: list[Node]) -> dict:
    """Summarize known RTS route DB structures without losing original syntax."""
    route_points = find_all(nodes, "RoutePoint")
    stations = sorted({
        value for point in route_points
        if (value := _scalar(point.first("StationName")))
    }, key=str.casefold)
    point_types: dict[str, int] = {}
    for point in route_points:
        kind = _scalar(point.first("PointType")) or "unknown"
        point_types[kind] = point_types.get(kind, 0) + 1
    return {
        "route_points": len(route_points),
        "stations": stations,
        "station_count": len(stations),
        "point_types": point_types,
        "train_routes": len(find_all(nodes, "TrainRoute")),
        "train_paths": len(find_all(nodes, "TrainPath")),
        "signal_units": len(find_all(nodes, "SignalUnit")),
        "junction_defaults": len(find_all(nodes, "Junction")),
    }
