# `LDNB` v3 Keyed Sections Map — *Streamlet Single* (Patch `1.130.87`)

Complete map of all **`34`** sorted lowercase **FNV-1 32-bit** keyed sections inside *Streamlet Single*'s `LDNB` v3 (`BNDL`) `architecture_data` blob (`104,853` B, `20×15 = 300` tiles, `Slot_00001112.save`).

- **All `34 / 34` (`100%`) keys** appear verbatim as little-endian `u32` constants inside macOS `Simulation.dylib`!
- **`18 / 34` (`52.9%`) keys** unhashed cleanly via `fnv1_32_lower(name)` (added **`WallPatternLayer` `0x69c99784`**!).
- **Companion docs:** [ldnb_v3_format_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/ldnb_v3_format_1_130_87.md) (container format & validator) · [buildbuy_pathplanner_snr_edge_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/buildbuy_pathplanner_snr_edge_1_130_87.md) (`Lot2DArray`/`Lot3DArray` RTTI)

---

## 1. All `34` Keyed Sections (*Streamlet Single*, `20×15 = 300` Tiles)

| Idx | FNV-1 Key | Unhashed Name (`Confidence`) | Size (B) | Tile Stride | Non-Zero % | Unique B | First 12 B (hex) |
|---:|---|---|---:|---|---:|---:|---|
| `0` | `0x0918e671` | *lot header block (`0x9f5cff10`)* | `676` | — | `39.6%` | `115` | `2a00000010ff5c9f00000000` |
| `1` | `0x0b188259` | **`StairManager`** *(exact)* | `135` | — | `34.1%` | `36` | `0f0000000101000000404000` |
| `2` | `0x1de7b2ac` | *(unknown 300×40B layer)* | `12,000` | `300×40B` | `3.1%` | `2` | `000000000000000000000000` |
| `3` | `0x2081b4e6` | **`Lot`** *(exact)* | `167` | — | `38.9%` | `34` | `1400000001000000ff030000` |
| `4` | `0x251d6fdc` | **`FloorPatternLayer`** *(exact)* | `12,000` | `300×40B` | `4.0%` | `5` | `000000000000000000000000` |
| `5` | `0x2d173f89` | **`TerrainPaintManager`** *(exact)* | `14,906` | — | `15.5%` | `256` | `040000000000000003000000` |
| `6` | `0x3e0a3111` | **`WaterLayer`** *(exact)* | `12,000` | `300×40B` | `0.0%` | `1` | `000000000000000000000000` |
| `7` | `0x42f8f4ba` | *(unknown 300×5B layer)* | `1,500` | `300×5B` | `0.0%` | `1` | `000000000000000000000000` |
| `8` | `0x44e749f6` | **`FloorManager`** *(exact)* | `7` | — | `57.1%` | `5` | `0d000000140f05` |
| `9` | `0x49b12b23` | *(unknown 8B param)* | `8` | — | `62.5%` | `6` | `0100000039ed893c` |
| `10` | `0x65859eb2` | *(unknown 300×5B layer)* | `1,500` | `300×5B` | `0.0%` | `1` | `000000000000000000000000` |
| `11` | `0x659efbf4` | *(unknown 300×40B layer)* | `12,000` | `300×40B` | `4.0%` | `2` | `000000000000000000000000` |
| `12` | `0x69c99784` | **`WallPatternLayer`** *(exact)* | `3,848` | — | `54.6%` | `91` | `300100001000070f15001500` |
| `13` | `0x72187564` | *(unknown 45B meta)* | `45` | — | `33.3%` | `7` | `010000000300010000000000` |
| `14` | `0x7b36e0d3` | **`WallGraph`** *(exact, `"TREV"`)* | `2,140` | — | `60.8%` | `25` | `090000000500000054524556` |
| `15` | `0x826c8b59` | **`PondManager`** *(exact)* | `6` | — | `16.7%` | `2` | `030000000000` |
| `16` | `0x881171f6` | **`RugManager`** *(exact)* | `8` | — | `12.5%` | `2` | `0200000000000000` |
| `17` | `0x908c01c8` | **`LotBlockLayer`** *(exact)* | `2,386` | — | `28.0%` | `76` | `02000000fb04000005000a00` |
| `18` | `0x90a9c827` | **`CeilingPatternLayer`** *(exact)* | `12,000` | `300×40B` | `3.1%` | `2` | `000000000000000000000000` |
| `19` | `0x9118fdff` | **`PlexManager`** *(exact)* | `36` | — | `19.4%` | `5` | `090000000000000000000000` |
| `20` | `0x93f3d6ef` | *(unknown 19B meta)* | `19` | — | `10.5%` | `3` | `050000000000000001000000` |
| `21` | `0xa276970b` | **`PondLayer`** *(exact)* | `2,400` | `300×8B` | `0.0%` | `1` | `000000000000000000000000` |
| `22` | `0xa691f240` | *(unknown 8B meta)* | `8` | — | `25.0%` | `3` | `7503000000000000` |
| `23` | `0xab53b0c5` | *(unknown 300×8B layer)* | `2,400` | `300×8B` | `0.0%` | `1` | `000000000000000000000000` |
| `24` | `0xc3d98b48` | **`RoofManager`** *(exact)* | `480` | — | `40.2%` | `51` | `0d0000000000000000000000` |
| `25` | `0xc59b5293` | *(unknown 300×1B tile mask)* | `300` | `300×1B` | `0.0%` | `1` | `000000000000000000000000` |
| `26` | `0xc9106475` | *(unknown 8B meta)* | `8` | — | `12.5%` | `2` | `0300000000000000` |
| `27` | `0xd2af154f` | *(unknown 300×5B layer)* | `1,500` | `300×5B` | `0.0%` | `1` | `000000000000000000000000` |
| `28` | `0xe17a612d` | **`FloorElevationLayer`** *(exact)* | `7,488` | *(floats)* | `73.0%` | `11` | `000080b7000080b7000000b8` |
| `29` | `0xe6405efa` | *(unknown 300×5B layer)* | `1,500` | `300×5B` | `0.0%` | `1` | `000000000000000000000000` |
| `30` | `0xe6bbd7de` | **`venue`** *(exact)* | `30` | — | `16.7%` | `6` | `06000000c66f000000000000` |
| `31` | `0xf22074aa` | *(unknown 338B meta)* | `338` | — | `4.4%` | `8` | `010000000300320100000100` |
| `32` | `0xf8b7fd69` | **`FloorPatternMap`** *(exact)* | `164` | — | `31.1%` | `24` | `000000000000000000000000` |
| `33` | `0xfad4c271` | *(unknown 8B meta)* | `8` | — | `12.5%` | `2` | `0600000000000000` |

---

## 2. Decoded Inner Section Structs (*Streamlet Single*, `20×15×5`)
- **`WallGraph` (`0x7b36e0d3`, `2,140` B):** `u32 version (9)`, `u32 count (5)`, tag **`"TREV"`** (`@+0x08`) followed by `u32 vertex_count (86)` and vertex coordinate records (`(x, z, level, ...)`).
- **`FloorPatternLayer` (`0x251d6fdc`, `12,000` B = `1,500 × 8` B):** **`120 / 1,500`** non-zero cells (e.g., cells `352..356` = `0700 0700 0700 0700` → four `u16` quadrant/corner pattern IDs indexing `FloorPatternMap`!).
- **`FloorPatternMap` (`0xf8b7fd69`, `164` B):** header `16` B zeros, `u32 pattern_count (6)`, followed by catalog/instance refs (`41812`, `0xb4f762c9`, ...).
- **`FloorElevationLayer` (`0xe17a612d`, `7,488` B = `1,872` `f32`):** height array (`1,204` unique floats, contains sentinel `NaN`/masked entries alongside valid heights).
- **`RoofManager` (`0xc3d98b48`, `480` B):** `u32 version (13)` + `f32 0.5 (0x3f000000)` + roof definitions.
- **`StairManager` (`0x0b188259`, `135` B):** `u32 version (15)`, `u32 count`, transform floats (`1.0f = 0x3f800000`).

## 3. Clean-Room Parsing Notes for `OpenTS4`'s SDL3 Lot Viewer
- **Minimum sections needed for a first 3D lot shell render:**
  1. **`FloorManager` (`0x44e749f6`)** — `0d 00 00 00 14 0f 05` → **`lot_width = 20 (0x14)`, `lot_depth = 15 (0x0f)`, `num_levels = 5 (0x05)`**!
  2. **`WallGraph` (`0x7b36e0d3`)** — `"TREV"` vertex/edge graph (`2,140` B on *Streamlet Single*) for walls/rooms.
  3. **`FloorPatternLayer` (`0x251d6fdc`)** + **`FloorPatternMap` (`0xf8b7fd69`)** — per-tile floor tiles (`300 × 40` B = `300 × 5 levels × 8 B`!).
  4. **`FloorElevationLayer` (`0xe17a612d`)** — float terrain/floor heights (`7,488` B).
  5. **`CeilingPatternLayer` (`0x90a9c827`)**, **`RoofManager` (`0xc3d98b48`)**, **`StairManager` (`0x0b188259`)**, **`WaterLayer` (`0x3e0a3111`)**, **`PondLayer` (`0xa276970b`)**, and **`LotBlockLayer` (`0x908c01c8`)**.
- **Bonus insight:** **`12,000 B = 20 × 15 × 5 levels × 8 B/tile`**, **`2,400 B = 20 × 15 × 8 B/tile`** (1 level), **`1,500 B = 20 × 15 × 5 levels × 1 B/tile`**, and **`300 B = 20 × 15 × 1 B/tile`**! Every lot grid layer scales directly from `(lot_width, lot_depth, num_levels)` inside `FloorManager`!

## 4. `Simulation.dylib` Call-Site Context for the `16` Remaining Keys

Testing `53,193` unique identifier tokens harvested from **both** `Simulation.dylib` and the main Client Mach-O (`The Sims 4`) plus an expanded `BuildBuy` dictionary yielded no additional `fnv1_32_lower` / `fnv1a_32_lower` hits beyond the **`18 / 34`** already unhashed. However, all **`16`** remaining LE `u32` constants cluster into **two exact loader/saver blocks** inside `Simulation.dylib`:

### Cluster A — `8` Grid Layers (`0x3dee69..0x3df1dc` reader / `0x3e1d7e..0x3e2355` writer)
| Idx | Key | Size (*Streamlet Single*) | Stride | `Simulation.dylib` Fat Offsets |
|---:|---|---:|---|---|
| `2` | `0x1de7b2ac` | `12,000` B | `W×D×L×8` | `0x3dee69`, `0x3e1d7e` |
| `11` | `0x659efbf4` | `12,000` B | `W×D×L×8` | `0x3def20`, `0x3e1eb4` |
| `7` | `0x42f8f4ba` | `1,500` B | `W×D×L×1` | `0x3df00f`, `0x3e216b` |
| `10` | `0x65859eb2` | `1,500` B | `W×D×L×1` | `0x3df07a`, `0x3e21c5` |
| `27` | `0xd2af154f` | `1,500` B | `W×D×L×1` | `0x3df0dd`, `0x3e221f` |
| `29` | `0xe6405efa` | `1,500` B | `W×D×L×1` | `0x3df140`, `0x3e2270` |
| `23` | `0xab53b0c5` | `2,400` B | `W×D×8` | `0x3df1a3`, `0x3e2355` |
| `25` | `0xc59b5293` | `300` B | `W×D×1` | `0x3df1dc`, `0x3e22e4` |

### Cluster B — `8` Lot Header / Metadata Sections (`0x1dc808..0x1de56f` & Subsystem Sites)
| Idx | Key | Size (*Streamlet Single*) | `Simulation.dylib` Fat Offsets |
|---:|---|---:|---|
| `0` | `0x0918e671` | `676` B *(holds `0x9f5cff10`)* | `0x1dcd66` |
| `9` | `0x49b12b23` | `8` B | `0x1de4c2`, `0x2f3d34`, `0x2f3dc4` |
| `13` | `0x72187564` | `45` B | `0x1de56f`, `0x3eda28`, `0x3edb0b` |
| `20` | `0x93f3d6ef` | `19` B | `0x3c1d44`, `0x3c1e74` |
| `22` | `0xa691f240` | `8` B | `0x1dc808`, `0x1dd61d` |
| `26` | `0xc9106475` | `8` B | `0x1de480`, `0x2c39c1`, `0x2c3d41` |
| `31` | `0xf22074aa` | `338` B | `0x1de3e2`, `0x399668`, `0x39993b` |
| `33` | `0xfad4c271` | `8` B | `0x2e720b`, `0x2e765e` |
