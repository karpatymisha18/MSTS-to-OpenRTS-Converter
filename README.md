# MSTS-to-OpenRTS-Converter

Standalone C++20 converter foundation for MSTS source data and the RTS/OpenRTS/RTrainSim scenario format. The original Python implementation is retained as a reference prototype; C++20 is primary on branch cpp-port.

## Build

Windows: cmake -S . -B build -A x64; cmake --build build --config Release; ctest --test-dir build -C Release --output-on-failure

Linux: cmake -S . -B build -DCMAKE_BUILD_TYPE=Release; cmake --build build -j; ctest --test-dir build --output-on-failure

## Commands

- msts-rts-converter inspect activity.act --out activity.json
- msts-rts-converter scenario-inspect scenario.act --out scenario.json
- msts-rts-converter route-inspect route.rtsdb --out route.json --svg route.svg
- msts-rts-converter parse route.rtst --out rtst-tree.json
- msts-rts-converter route-folder

scenario-inspect analyzes the RTS/SIMISA scenario hierarchy, extracts header metadata, reports major sections and repeated blocks, counts event categories and action blocks, and emits first-level event summaries. Unknown blocks, nesting, ordering and repeated children remain available through generic parse.

The parser currently handles text SIMISA and UTF-16 text decoding. Full binary/compressed SIMISA decoding is not implemented. The .rtst and .tdb schemas still need validation against complete reference files. The SVG is a coordinate overview, not yet a topology-aware track diagram. Runnable RTS activity export is not implemented yet.

The original Python source and tests remain under src/ and tests/ for reference.
