# Scaleform GFx UI (`UI.package`)

## Architecture
*The Sims 4*'s entire UI (splash, loading screen, main menu, live HUD, Build/Buy, Options, Save modal, and script-mod popups) is built with **Autodesk Scaleform GFx** (Flash / ActionScript 3).

Verified directly against `/Applications/EA Games/The Sims 4.app/Contents/Data/Client/UI.package`:
- **`258 / 258`** uncompressed `GFX` v15 movies (`src/gfx/gfx_movie.cpp`).
- **`732 / 732`** DDS sprite atlases (`581` are `512–2048px` `ATI2`).
- **`425 / 425`** `DefineExternalImage2` (`tag 1009`) filenames resolve **100%** to `UI.package` DDS entries via **`opents4::core::fnv64(stem)`** (stripping `.dds`) (`src/gfx/gfx_sprite_atlas.cpp`).
- **`6,774`** `DefineSubImage` (`tag 1008`) UV sub-rectangles map individual icons/buttons/panels out of those atlases.
- **`5,044`** `SymbolClass` (`tag 76`) entries (`4,461` unique AS3 widget linkage names).
- **`258 / 258`** `DoABC2` (`tag 82`) AVM2 bytecode blocks parsed through constant pools, namespaces, `ns_sets`, and multinames (`3,273,798` strings) (`src/gfx/abc_parser.cpp`).

## Community Inspection Tools
- **JPEXS Free Flash Decompiler (FFDec)** — used by UI modders to inspect `.gfx` timelines, shapes, and AS3 bytecode extracted from `UI.package`.
- **Sims 4 Studio** — handles `DST` / `DDS` atlas export/import.
