# MSTS-to-OpenRTS-Converter

A standalone converter project for MSTS activities and the shared RTS/OpenRTS/RTrainSim scenario format.

## Current status: parser foundation

This first version provides:
- SIMISA text lexer/parser with nested blocks and repeated fields preserved;
- UTF-8/UTF-16 text decoding (including BOM detection);
- extraction of common MSTS activity metadata, player service, traffic services, events, messages and location triggers;
- generic RTS/SIMISA parsing and structural summary;
- JSON inspection output for comparing source and target scenarios.

**Important:** the final RTS exporter is deliberately not enabled yet. The supplied RTS and MSTS samples are excerpts, not complete files. The parser must first be checked against complete files and the exact target fields before writing runnable scenarios. Unknown fields are preserved in the syntax tree instead of being discarded.

## Requirements

- Python 3.10+
- No third-party dependencies

## Usage

```powershell
py -m pip install -e .
msts-rts-converter inspect "C:\path\scenario.act" --format json --out activity.json
msts-rts-converter inspect "C:\path\working_rts_scenario" --format json --out rts.json
msts-rts-converter compare activity.json rts.json
```

You can also run directly from the repository:

```powershell
py -m src.msts_rts_converter.cli inspect "C:\path\scenario.act" --format json
```

## Planned stages

1. Validate the parser against complete MSTS `.act` and working RTS scenario files.
2. Parse `.srv`, `.pat`, `.con`, route `.tdb`, `.rtst` and `.rtsdb`.
3. Build a route-aware intermediate scenario model.
4. Map MSTS services, consists, stops, event triggers and outcomes to RTS equivalents.
5. Export one common RTS scenario format for OpenRTS and RTrainSim.
6. Add validation and round-trip tests.

## Data preservation

The parser keeps original node order, repeated nodes, raw scalar values and unknown blocks. This is important because scenario formats often contain repeated fields and engine-specific extensions.
