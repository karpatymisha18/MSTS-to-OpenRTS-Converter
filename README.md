# MSTS-to-OpenRTS-Converter

Standalone C++20 converter foundation for MSTS source data and the RTS/OpenRTS/RTrainSim scenario format. The original Python implementation is retained as a reference prototype; C++20 is primary on branch cpp-port.

## Build

Windows: `cmake -S . -B build -A x64`; `cmake --build build --config Release`; `ctest --test-dir build -C Release --output-on-failure`.

Linux: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`; `cmake --build build -j`; `ctest --test-dir build --output-on-failure`.

## Windows GUI

The Windows build includes `msts-rts-converter-gui.exe`. The GUI can locate the MSTS `ROUTES` folder from the Windows registry or let you browse to a specific route folder, scan `.act`, `.srv`, `.pat`, `.trf`, and sibling `TRAINS/CONSISTS/*.con` assets, analyze ACT files, and convert scenarios directly from the window. Choose an output folder; the GUI writes converted `.rts.act` files, linked `.con` / `.pat` assets, and per-scenario warning reports there. When the selected folder is the global `ROUTES` folder, each ACT's `RouteID` is used to select its matching route subfolder when present.

## CLI

- `msts-rts-converter inspect activity.act --out activity.json`
- `msts-rts-converter scenario-inspect scenario.act --out scenario.json`
- `msts-rts-converter scenario-convert source.act --out converted.act [--route route-folder] [--report warnings.txt]`
- `msts-rts-converter route-inspect route.rtsdb --out route.json --svg map.svg`
- `msts-rts-converter parse route.rtst --out rtst-tree.json`
- `msts-rts-converter route-folder`

`scenario-convert` converts the legacy nested `Tr_Activity` structure into an RTS-style activity header, player service, timer events, location triggers, startup briefing, and completion outcomes. With `--route`, it recursively resolves the player's `.srv`, follows its `Train_Config` and `PathID` references, reads the corresponding `.con` and `.pat`, merges the ACT `ActivityObjects` wagons into the player `TrainCfg`, updates `NextWagonUID`, and writes the linked consist/path beside the output activity. For example:

```powershell
msts-rts-converter scenario-convert "ROUTES/Zilupe_3.6/ACTIVITIES/Gruzovoi_do_Aizkraukle.act" --route "ROUTES/Zilupe_3.6" --out "out/Gruzovoi_do_Aizkraukle.act"
```

The supplied test archive's player `.con` contains two 2TE10M engine units; the 37 freight wagons are in the ACT `ActivityObjects` list and are merged by matching their source `UiD` values. The referenced `.trf` is parsed and each traffic entry is resolved through its `.srv` to its `.con` and `.pat`; linked traffic services and their assets are added to the output folder. The `--route` argument may point at the extracted route folder (`ROUTES/Zilupe_3.6`) or the archive's extracted root; asset lookup also checks the route folder's parent directories so the sibling `TRAINS/CONSISTS` folder is found. Pickup/all-stops actions, loose-wagon placement, and route topology still need dedicated conversion and validation. The output is a structural conversion and must be tested in RTS before being treated as a runnable scenario.

The parser currently supports UTF-8, Windows-1251 legacy text, and UTF-16 text decoding. Full binary/compressed SIMISA decoding is not implemented. The SVG is a coordinate overview, not yet a topology-aware track diagram. The `.rtst` and `.tdb` schemas still need validation against complete reference files. The original Python source and tests remain under `src/` and `tests/` for reference.
