from __future__ import annotations
import argparse
import json
from pathlib import Path
from .simisa import parse_file
from .analyze import analyze, compare_summaries
from .route import inspect_rtsdb


def main():
    parser = argparse.ArgumentParser(prog="msts-rts-converter")
    sub = parser.add_subparsers(dest="command", required=True)

    inspect_p = sub.add_parser("inspect", help="Parse and summarize a SIMISA activity/scenario file")
    inspect_p.add_argument("file")
    inspect_p.add_argument("--out", "-o")
    inspect_p.add_argument("--format", choices=("json",), default="json")

    route_p = sub.add_parser("route-inspect", help="Inspect an RTS route database (.rtsdb)")
    route_p.add_argument("file")
    route_p.add_argument("--out", "-o")

    compare_p = sub.add_parser("compare", help="Compare two previously generated JSON summaries")
    compare_p.add_argument("source_json")
    compare_p.add_argument("target_json")
    compare_p.add_argument("--out", "-o")

    args = parser.parse_args()
    if args.command == "inspect":
        nodes = parse_file(args.file)
        result = analyze(nodes, Path(args.file).name)
    elif args.command == "route-inspect":
        nodes = parse_file(args.file)
        result = {"source_file": Path(args.file).name, "route_database": inspect_rtsdb(nodes)}
    else:
        source = json.loads(Path(args.source_json).read_text(encoding="utf-8"))
        target = json.loads(Path(args.target_json).read_text(encoding="utf-8"))
        result = compare_summaries(source, target)

    output = json.dumps(result, ensure_ascii=False, indent=2)
    if args.out:
        Path(args.out).write_text(output + "\n", encoding="utf-8")
        print(f"Saved: {args.out}")
    else:
        print(output)


if __name__ == "__main__":
    main()
