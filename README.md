# MSTS-to-OpenRTS-Converter

Standalone C++20 converter foundation for MSTS activities and the shared RTS/OpenRTS/RTrainSim scenario format. The original Python implementation is retained as a reference prototype; C++20 is the primary build target on branch cpp-port.

## Build (Windows / Visual Studio / MSVC)

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Build (Linux / GCC or Clang)

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

## Commands

```text
msts-rts-converter inspect activity.act --out activity.json
msts-rts-converter route-inspect route.rtsdb --out route.json --svg route.svg
msts-rts-converter parse route.rtst --out rtst-tree.json
msts-rts-converter route-folder
```

The parser preserves unknown SIMISA blocks, order and repeated children. The current route analyzer understands verified RTSDB blocks RoutePoint, TrainRoute, TrainPath, SignalUnit and Junction. route-folder checks standard Microsoft Train Simulator registry locations on Windows.

## Current scope

The C++20 parser, activity metadata inspector, RTSDB inspector and coordinate SVG overview are implemented. The exporter does **not** yet write runnable RTS activities. .rtst and .tdb structures still need validation against complete real files before route-aware conversion can be claimed. The SVG is a coordinate overview of RoutePoint/Point1, not yet a topology-aware track diagram.

The original Python source and tests remain in the repository under src/ and tests/ for reference.
