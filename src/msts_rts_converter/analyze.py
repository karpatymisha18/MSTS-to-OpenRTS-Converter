"""Extract a useful, loss-minimizing summary from MSTS and RTS scenario trees."""
from __future__ import annotations
from .simisa import Node, find_all, first


def scalar(nodes: list[Node], name: str, default=None):
    n = next((x for x in nodes if x.name.casefold() == name.casefold()), None)
    return n.scalar(default) if n else default


def values(node: Node | None):
    return node.values() if node else []


def _event_summary(event: Node) -> dict:
    loc = event.first("Location")
    outcomes = event.first("Outcomes")
    outcome_list = []
    if outcomes:
        for out in outcomes.children():
            outcome_list.append({"type": out.name, "values": out.values(), "text": out.scalar() if out.name.casefold() in ("displaymessage", "showmessage", "showhint") else None})
    return {"event_type": next((x.name for x in event.children() if x.name.startswith("EventType")), None), "id": scalar(event.children(), "ID"), "name": scalar(event.children(), "Name"), "time": scalar(event.children(), "Time"), "location": values(loc), "trigger_on_stop": scalar(event.children(), "TriggerOnStop"), "outcomes": outcome_list}


def _stop_groups(container: Node) -> list[dict]:
    groups: list[dict] = []
    current: dict = {}
    keys = {"ArrivalTime": "arrival_time", "DepartTime": "depart_time", "SkipCount": "skip_count", "DistanceDownPath": "distance_down_path", "PlatformStartID": "platform_start_id"}
    for item in container.children():
        key = keys.get(item.name)
        if not key:
            continue
        if key == "arrival_time" and current:
            groups.append(current)
            current = {}
        current[key] = item.scalar()
    if current:
        groups.append(current)
    return groups


def _service_summary(service: Node) -> dict:
    kids = service.children()
    stops = []
    for child in kids:
        if child.name.casefold() == "player_traffic_definition":
            stops.extend(_stop_groups(child))
        elif child.name.casefold() == "stop":
            stops.append({"skip_count": scalar([child], "SkipCount"), "distance_down_path": scalar([child], "DistanceDownPath"), "platform_start_id": scalar([child], "PlatformStartID"), "arrival_time": scalar([child], "ArrivalTime"), "depart_time": scalar([child], "DepartTime")})
    return {"name": service.name, "start_time": service.values()[0] if service.values() else None, "uid": scalar(kids, "UiD"), "efficiency": scalar(kids, "Efficiency"), "skip_count": scalar(kids, "SkipCount"), "stops": stops}


def analyze(nodes: list[Node], source_name: str = "") -> dict:
    activity = first(nodes, "Tr_Activity") or (nodes[0] if nodes else None)
    header = first(nodes, "Tr_Activity_Header") or first(nodes, "Activity_Header")
    metadata = {}
    if header:
        for key in ("RouteID", "Name", "Description", "Briefing", "CompleteActivity", "Type", "Mode", "StartTime", "ActivityStarts", "Season", "Weather", "PathID", "StartingSpeed", "Duration", "Difficulty"):
            val = scalar(header.children(), key)
            if val is not None:
                metadata[key] = val
    events = [_event_summary(ev) for ev in find_all(nodes, "EventCategoryTime") + find_all(nodes, "EventCategoryLocation") + find_all(nodes, "EventCategoryAction")]
    services = []
    for block_name in ("Player_Service_Definition", "Traffic_Definition"):
        for block in find_all(nodes, block_name):
            services.append({"definition_type": block_name, "name": block.values()[0] if block.values() else None, "services": [_service_summary(x) for x in block.children()]})
    activity_objects = []
    for obj in find_all(nodes, "ActivityObject"):
        activity_objects.append({"object_type": scalar(obj.children(), "ObjectType"), "id": scalar(obj.children(), "ID"), "direction": scalar(obj.children(), "Direction"), "tile": values(obj.first("Tile")), "train_configs": len(find_all(obj.children(), "TrainCfg")), "wagons": len(find_all(obj.children(), "Wagon")), "engines": len(find_all(obj.children(), "Engine"))})
    messages = []
    for node_name in ("DisplayMessage", "ShowMessage", "ShowHint"):
        for msg in find_all(nodes, node_name):
            messages.append({"type": node_name, "text": msg.scalar()})
    return {"source_file": source_name, "root_nodes": [n.name for n in nodes], "activity_root": activity.name if activity else None, "metadata": metadata, "service_groups": services, "events": events, "activity_objects": activity_objects, "messages": messages, "counts": {"nodes": sum(1 for _ in _walk(nodes)), "events": len(events), "service_groups": len(services), "activity_objects": len(activity_objects), "messages": len(messages)}, "syntax_tree": [n.to_dict() for n in nodes]}


def _walk(nodes):
    for n in nodes:
        yield n
        yield from _walk(n.children())


def compare_summaries(source: dict, target: dict) -> dict:
    sm, tm = source.get("metadata", {}), target.get("metadata", {})
    return {"source": source.get("source_file"), "target": target.get("source_file"), "metadata_keys": {"source_only": sorted(set(sm) - set(tm)), "target_only": sorted(set(tm) - set(sm)), "common": sorted(set(sm) & set(tm))}, "counts": {"source": source.get("counts", {}), "target": target.get("counts", {})}, "note": "Structural comparison only. Matching field names do not prove identical runtime semantics."}
