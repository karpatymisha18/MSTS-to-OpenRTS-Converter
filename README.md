# MSTS-to-OpenRTS-Converter

Standalone C++20 converter foundation for MSTS source data and the RTS/OpenRTS/RTrainSim scenario format. The original Python implementation is retained as a reference prototype; C++20 is primary on branch cpp-port.

## Build

Windows: `cmake -S . -B build -A x64`; `cmake --build build --config Release`; `ctest --test-dir build -C Release --output-on-failure`.

Linux: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`; `cmake --build build -j`; `ctest --test-dir build --output-on-failure`.

## Windows GUI

The Windows build now includes `msts-rts-converter-gui.exe`. It lets you select an MSTS scenario folder, recursively finds `.act`, `.srv`, `.pat`, and `.con` files, and can generate structural JSON analysis reports for `.act` files in a chosen output folder.

**Important:** this is the first GUI/inventory stage, not yet a completed MSTS-to-RTS exporter. The current parser supports UTF-8, Windows-1251 legacy text, and UTF-16 text decoding; full binary/compressed SIMISA decoding and runnable RTS scenario serialization are not implemented. The Win32 GUI uses Unicode controls and Segoe UI. Do not treat analysis JSON files as RTS scenario files.

## CLI

- `msts-rts-converter inspect activity.act --out activity.json`
- `msts-rts-converter scenario-inspect scenario.act --out scenario.json`
- `msts-rts-converter route-inspect route.rtsdb --out route.json --svg map.svg`
- `msts-rts-converter parse route.rtst --out rtst-tree.json`
- `msts-rts-converter route-folder`

The SVG is a coordinate overview, not yet a topology-aware track diagram. The `.rtst` and `.tdb` schemas still need validation against complete reference files. The original Python source and tests remain under `src/` and `tests/` for reference.


Legacy Cyrillic text: valid UTF-8 is preserved; non-UTF-8 legacy text is interpreted as Windows-1251 and converted to UTF-8 for parsing and JSON output. This does not replace the still-needed support for binary/compressed SIMISA files.
