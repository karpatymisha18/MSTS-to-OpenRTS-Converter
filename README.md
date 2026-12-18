# MSTS-to-OpenRTS-Converter

Standalone C++20 converter foundation for MSTS source data and the RTS/OpenRTS/RTrainSim scenario format. The original Python implementation is retained as a reference prototype; C++20 is primary on branch cpp-port.

## Build

Windows: `cmake -S . -B build -A x64`; `cmake --build build --config Release`; `ctest --test-dir build -C Release --output-on-failure`.

Linux: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`; `cmake --build build -j`; `ctest --test-dir build --output-on-failure`.

## Windows GUI

The Windows build includes `msts-rts-converter-gui.exe`. It lets you select an MSTS scenario folder, recursively finds `.act`, `.srv`, `.pat`, and `.con` files, and can generate structural JSON analysis reports for `.act` files in a chosen output folder.

The GUI inventory/analyzer is still diagnostic; the new first-pass scenario exporter is currently exposed through the CLI.

## CLI

- `msts-rts-converter inspect activity.act --out activity.json`
- `msts-rts-converter scenario-inspect scenario.act --out scenario.json`
- `msts-rts-converter scenario-convert source.act --out converted.act [--report warnings.txt]`
- `msts-rts-converter route-inspect route.rtsdb --out route.json --svg map.svg`
- `msts-rts-converter parse route.rtst --out rtst-tree.json`
- `msts-rts-converter route-folder`

`scenario-convert` currently converts the legacy nested `Tr_Activity` structure into an RTS-style activity header, player service, timer events, location triggers, the startup briefing message, and successful-completion outcomes. The output `.act` is written as UTF-16 LE with a BOM, matching the supplied working RTS reference.

**Not yet a complete runnable conversion:** the source scenario's external route path, player locomotive consist, traffic services, and loose-wagon placement need route/trainset data. The source's 37-wagon `TrainCfg` is detected but not yet exported as an RTS consist; unsupported pickup/all-stops actions and unavailable traffic definitions are listed in the warnings report. Do not assume the generated scenario is ready to run until the referenced `.pat` / `.con` assets are resolved and tested in RTS.

The parser currently supports UTF-8, Windows-1251 legacy text, and UTF-16 text decoding. Full binary/compressed SIMISA decoding is not implemented. The SVG is a coordinate overview, not yet a topology-aware track diagram. The `.rtst` and `.tdb` schemas still need validation against complete reference files. The original Python source and tests remain under `src/` and `tests/` for reference.
