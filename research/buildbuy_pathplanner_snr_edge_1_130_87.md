# `BuildBuy`, `PathPlanner` & `SNR` Looped-Sample Edge Cases (Patch `1.130.87`)

Strictly read-only binary RTTI / bytecode / audio-framing sweep closing out three remaining implementation details for `OpenTS4-RS`.

---

## 1. `EA::Sims4::BuildBuy` (`309` Unique RTTI) & Lot Grid Architecture

Recovered from macOS `Simulation.dylib` (`arm64` slice):

- **2D Lot Tile Arrays (`Lot2DArray<T>`):** `HeightConstraint`, `PondTileElevations`, `i8`, `f32`, `u8`
- **3D Lot Tile Arrays (`Lot3DArray<T>` — indexed by `(x, z, level)`):**
  - `WallTile`
  - `RoomManager::RoomIdTile`
  - `TileBlockIds`
  - `FloorManager::FloorProductTileIndices`
  - `TileFloorVisibility`
  - `PlexManager::TilePlexIds`
  - `ModularPieceIdTile`
  - `i8`, `u8`
- **Key Managers & Undoable Ops:** `Lot`, `LotManager`, `BlockLayer`, `FriezeLayer`, `FoundationManager`, `RugManager`, `RadialRoofType`, `CutoutPolyResource`, `OpClearLot`, `OpBlockMove`, `OpHouseMove`, `OpRoofBase`.
- **Clean-room takeaway:** Matches the `300`-tile (`20×15`) `Lot2DArray`/`Lot3DArray` grids we observed inside *Streamlet Single*'s `LDNB` v3 sections (`5 × 12,000` B, `2 × 2,400` B, `4 × 1,500` B, `1 × 300` B)!

---

## 2. `EA::Sims4::PathPlanner` (`109` Unique RTTI) & Navmesh Wiring

- **Exact triangulation algorithm:** **`SeLct`** (**Local Clearance Triangulation**) — `SeLct`, `SeLctPolygon`, `SeLctSymEdge`, `SeLctVertex`, `SeLctPortal`, `SeLctQuery`, `SeLctQueryData`, `SeSearch`, `DetourFinder`, `DetourNode`.
- **Surface-keyed maps (`eastl::hash_map`):**
  - `Routing::SurfaceIdentifier → SeLct*` (one navmesh per routing surface / level)
  - `Routing::SurfaceIdentifier → LotLevelBaseFootprint*`
  - `Routing::SurfaceIdentifier → SurfaceProperties*`
  - `u64 → SeLctPortal*` (stairs / ladders / doors)
  - `u64 → CachedFootprint*` (dynamic object contours via `CachedContourChangeInfo` & `ObjectRoutingFootprint`)
- **Python `build_buy.py` callback wiring:**
  - `c_api_wall_contour_update(zone_id, wall_type)` → dispatches `zone.wall_contour_update_callbacks`
  - `c_api_foundation_and_level_height_update(zone_id)` → dispatches `zone.foundation_and_level_height_update_callbacks`
  - `c_api_navmesh_update(zone_id)` → **no-op in Python** (`consts: [None]`); actual rebuild happens natively via `NavmeshBuildMsg` on the next `flush_planner()` / query access!
- **Key native signature string:** `ffO!K:get_wall_contours` (`float, float, PyObject*, uint64`).

---

## 3. `SNR` (`0x01A527DB`) `6 / 997` Non-EOF Edge Cases — 100% Solved!

All **`6 / 6`** samples that failed the naive `+0x08` block walk share **`samp_flags = 0x20`** (`b[4] & 0x20 != 0`), indicating a **looped EA `SNR` header** with an extra **`u32 BE loop_start`** field inserted at `+0x08`:

```c
// EA SNR (0x01A527DB) header (big-endian)
uint8_t  codec;          // +0x00: 0x05 (EALayer3 v2)
uint8_t  chan_flags;     // +0x01: 0x00 mono, 0x04 stereo
uint16_t sample_rate;    // +0x02: BE (32000, 44100, 48000)
uint32_t sample_word;    // +0x04: top byte = flags (0x20 = looped), low 24b = sample_count
// if (sample_word & 0x20000000):
uint32_t loop_start;     // +0x08: BE loop start sample (0 on all 6 samples)
// block_size follows at +0x08 (non-looped) or +0x0c (looped)!
```

### Exact EOF Verification (`6 / 6` Exact Match → `997 / 997 = 100.0%`!)
| Archive | `instance_id` | Flags | Sample Rate | Samples | Block Size (`+0x0c`) | `+ 12` vs. File Size |
|---|---|---:|---:|---:|---:|---|
| `ClientDeltaBuild1` | `0x83ae2d29c0d93d60` | `0x20` (stereo) | `44,100` | `1,100,990` | `504,534` (`0x07b2d6`) | `504,546 == 504,546` **exact** |
| `ClientDeltaBuild2` | `0xdc3f53e7e42d7b8d` | `0x20` (stereo) | `44,100` | `860,737` | `399,107` (`0x061703`) | `399,119 == 399,119` **exact** |
| `ClientDeltaBuild5` | `0x5dfb049a662019e3` | `0x20` (mono) | `44,100` | `605,875` | `138,378` (`0x021c8a`) | `138,390 == 138,390` **exact** |
| `ClientDeltaBuild5` | `0x7a5cf7862c49a9f8` | `0x20` (mono) | `44,100` | `643,507` | `143,006` (`0x022e9e`) | `143,018 == 143,018` **exact** |
| `ClientDeltaBuild5` | `0x4cde8f9453781a3e` | `0x20` (stereo) | `44,100` | `1,252,599` | `573,574` (`0x08c086`) | `573,586 == 573,586` **exact** |
| `ClientDeltaBuild5` | `0x788cdcd2cafc6804` | `0x20` (mono) | `44,100` | `494,334` | `155,778` (`0x026082`) | `155,790 == 155,790` **exact** |

---

## 4. Clean-Room Impact on `OpenTS4-RS`
1. **Audio decoder (`opents4-core`):** Checking `b[4] & 0x20` to skip the optional 4-byte `loop_start` word raises `SNR` block-framing integrity from `99.4%` to **`100.0%` (`997 / 997`)**.
2. **Lot loader (`LDNB` v3):** Organize lot memory around `Lot2DArray<T>` and `Lot3DArray<T>` keyed by `(x, z, level)`.
3. **Routing / A*:** Key navmeshes per `Routing::SurfaceIdentifier` and treat `c_api_navmesh_update` as lazy invalidation (rebuild on demand via `flush_planner()`), with `SeLct`-style clearance checks or grid A* on top of `Lot3DArray<WallTile>`.
