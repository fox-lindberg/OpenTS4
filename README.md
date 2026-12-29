# OpenTS4

A clean-room, open-source **C++20** engine and toolchain for *The Sims 4*, built from the ground up against publicly observable file formats and runtime modding interfaces.

> **Clean-Room & Legal Notice:** OpenTS4 contains **no** EA/Maxis source code, binaries, game assets, extracted tuning, or copyrighted data. To use the runtime or asset tools against *The Sims 4*, you must supply your own legally owned copy of the game. *The Sims 4* is a trademark of Electronic Arts Inc.

---

## Features & Current Status

- **Core Foundation (`src/core/`)**
  - EA FNV-1 hashing (`fnv32`, `fnv64`, `fnv24`, `fnv32_highbit`) and 128-bit `TgiKey` resource identifiers matching `_hashutil`.
  - Y-up 2D/3D math primitives (`Vec2`, `Vec3`, `Quat`, `Transform`, `Rect2D`).
  - Thread-safe structured logger (`trace`).
- **Assets & Package Layer (`src/assets/`)**
  - **DBPF 2.1** (`.package` & `.save`) reader with constant-field index decoding and O(1) TGI lookup.
  - Bounds-checked decompression for **Uncompressed (`0x0000`)**, **zlib (`0x5A42`)**, **EA RefPack / QFS (`0xFFFF`)**, and **Deleted (`0xFFE0`)** payloads.
  - Layered multi-archive **`ResourceManager`** + real **`Resource.cfg`** parser (`Priority` + `PackedFile` glob rules) supporting CC `.package` overrides.
  - **`STBL` v5** (`0x220557DA`) localization table parser.
  - **`DDS` / EA `DST`** texture header parser and `RGBA8` pixel decoder (**32-bit BGRA/RGBA**, **`ATI2`/BC5**, split **YCoCg+Alpha `ATI2N`**, **`DXT1`**, **`DXT5`**, **`DST1`**, **`DST5`** with full mip-chain plane unshuffling).
  - **`RLE2` (`0x3453CF95`)** BC3/DXT5 and **`LRLE` V002 (`0x2BC04EDF`)** CAS texture decoders (`src/assets/rle.*`, `src/assets/lrle.*`).
  - **`LDNB` v3 (`BNDL`)** lot architecture loader (`src/assets/ldnb.*`, `src/assets/architecture.*`): `WallGraph` (`"TREV"` / `"TCES"`), `FloorPatternMap`, `FloorPatternLayer`, and `FloorElevationLayer` with `NaN` cutaway handling.
  - **`RCOL`** container parser + **`MODL`/`MLOD` `VBUF` v257 / `IBUF` v2** 3D mesh decoder (8-byte quantized `i16x4` positions + delta-encoded `int16` indices) and **`MATD`** diffuse/normal/specular key extraction.
  - **Scaleform `GFX` / `SWF` shim & Ruffle host (`src/gfx/`, `crates/opents4_ruffle/`)**: `.gfx` → `FWS` SWF rewriter, DDS atlas → `DefineBitsLossless2` (tag `36`), 9 shared `DefineCompactedFont` (tag `1005`) mappings, eager AVM2 bootstrap (`LocKey` → `Strings_ENG_US.package` STBL with `{0.Money}` formatting, `TuningTagsUtils`, `CommunicationManager` singleton + `SendUIMessage` push bridge), and multi-layer `opents4_ruffle` C ABI bridge.
- **Protocol & Runtime (`src/protocol/`, `src/runtime/`)**
  - Thread-safe **`OmegaBus`** (`_omega.send` simulation → client message pipe).
  - Case-insensitive **`CommandRegistry`** (`_commands`).
  - Zero-dependency **Protocol Buffers** binary wire-format encoder/decoder (`ProtoReader` / `ProtoWriter`).
  - Headless **`EngineHost`** (`opents4_cli`) and optional embedded **Python 3.7** host (`opents4_pyboot`) implementing clean-room native shims for all 33 observed EA/Sims 4 modules.
- **World, Simulation & Rendering (`src/world/`, `src/sim/`, `src/render/`)**
  - `Lot` bounds, bilinear `TerrainGrid`, `SpatialIndex` (footprint collision, ray-marched line-of-sight), 8-directional A* pathfinder with corner-cutting prevention, and `Zone`.
  - `ServerClock` (pause / 1x / 2x / 4x) and `Distributor` streaming entity transforms over `OmegaBus`.
  - Y-up `OrbitCamera` + native **SDL3** viewers.

### Tools Included

| Binary | Purpose |
| :--- | :--- |
| `dbpf_inspect` | Inspect DBPF 2.1 headers, compression stats, type histograms, and verify all entries (`--verify-all`). |
| `stbl_lookup` | Load and query `STBL` v5 strings from `Strings_*.package`. |
| `opents4_cli` | Headless runtime mounting base data + optional `Mods/Resource.cfg` with interactive console commands. |
| `opents4_ui_viewer` | Native **SDL3** viewer decoding real `UI.package` Scaleform `GFX` headers and `DDS`/`DST`/`ATI2` textures. |
| `opents4_mesh_viewer` | Native **SDL3** 3D wireframe viewer orbiting real `MODL`/`VBUF`/`IBUF` objects from `ClientFullBuild*.package`. |
| `opents4_viewer` | Hardware-accelerated **SDL3 Metal (`SDL_GPU`)** viewer with zero-CLI auto-discovery, `GameState` startup pipeline, real `LDNB` v3 walls/floors + `MODL` lot rendering, `SaveGameData` household funds, and multi-layer Ruffle `UI.package` HUD (`pressstart` → `saveloadmenu` → `InLot` + `B` Build/Buy, `N` Needs, `Esc` Menu). |
| `opents4_pyboot` | Optional embedded Python 3.7 host (`-DOPENTS4_ENABLE_PYTHON37=ON`) loading user-owned TS4 Python archives, mods, and `.save` files. |

---

## Building From Source

### Requirements
- C++20 compiler (Apple Clang / GCC / MSVC)
- **CMake 3.20+** and **Ninja**
- **zlib**
- **SDL3** *(optional, enables the graphical viewers and Metal `SDL_GPU` renderer)*
- **Rust & Cargo** *(optional, enables embedded `opents4_ruffle` Scaleform UI host)*
- **Python 3.7** *(optional, enables `opents4_pyboot`)*

### Build & Run Tests

```bash
# Build the optional embedded Ruffle bridge (enables real UI.package .gfx rendering)
cargo build --release --manifest-path crates/opents4_ruffle/Cargo.toml

# Configure, build, and run tests
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

### Example Usage

```bash
# Launch the Metal viewer (auto-discovers local TS4 install and Slot_*.save files)
./build/opents4_viewer

# Inspect and verify a DBPF 2.1 package or save file
./build/dbpf_inspect "/path/to/SimulationPreload.package" --verify-all

# Look up localized strings
./build/stbl_lookup "/path/to/Strings_ENG_US.package"

# Browse UI / texture assets in SDL3
./build/opents4_ui_viewer --ui-pkg "/path/to/UI.package"

# Orbit 3D MODL meshes in SDL3
./build/opents4_mesh_viewer --pkg "/path/to/ClientFullBuild0.package"

# Boot the headless runtime with base data and CC mods
./build/opents4_cli --app-dir "/path/to/The Sims 4.app/Contents" --user-dir "/path/to/The Sims 4" --mount-mods
```

---

## Documentation
- [research/README.md](research/README.md) — Clean-room format specifications and patch `1.130.87` research notes (34 documents).
- [docs/architecture_graph.md](docs/architecture_graph.md) — Layered architecture diagram and native module map.
- [Blockers.md](Blockers.md) — Running log of resolved and active compatibility blockers.
- [third-party-apps.md](third-party-apps.md) — Third-party libraries and attribution (including Ruffle).

## Acknowledgments & Third-Party Licenses
OpenTS4 embeds [Ruffle](https://github.com/ruffle-rs/ruffle) (`v0.7.1`, unmodified upstream crates `ruffle_common`, `ruffle_core`, and `ruffle_render_wgpu`) through its own bridge crate `opents4_ruffle` (`crates/opents4_ruffle/`) to execute rewritten Scaleform UI movies. OpenTS4 is **not** an official Ruffle build or fork; please report Scaleform UI issues to OpenTS4 rather than upstream Ruffle.

* **Upstream Project:** [ruffle-rs/ruffle](https://github.com/ruffle-rs/ruffle)
* **Upstream License:** Dual-licensed under MIT and Apache 2.0 (used here under the **MIT License**). See [LICENSE-RUFFLE](LICENSE-RUFFLE) and [third-party-apps.md](third-party-apps.md) for full copyright and license details.

## License
Released under the [GNU General Public License v3.0 (GPLv3)](LICENSE).
