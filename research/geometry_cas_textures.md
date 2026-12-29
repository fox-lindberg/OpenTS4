# The Sims 4 Geometry, CAS Part & Texture Formats: `MODL`, `MLOD`, `CASP`, `RLE2` & `LRLE` (Patch `1.130.87`)

Read-only specification verified directly against patch `1.130.87` `ClientDeltaBuild0–8.package` archives. All five formats use DBPF **`zlib` (`0x5A42`)** compression.

---

## 1. Active Resource Counts (`ClientDeltaBuild0–8.package`)

| Format | Type ID | Active Count | Version Observed |
|---|---|---:|---|
| **`CASP`** | `0x034AEECB` | **`25,790`** | `52` (`0x34`) |
| **`MLOD`** | `0x01D10F34` | **`18,660`** | RCOL v3 |
| **`RLE2`** | `0x3453CF95` | **`15,432`** | `DXT5` + `RLE2` |
| **`MODL`** | `0x01661233` | **`9,327`** | RCOL v3 |
| **`LRLE`** | `0x2BC04EDF` | **`4,714`** | `LRLE` v0 |

---

## 2. `MODL` (`0x01661233`) & `MLOD` (`0x01D10F34`) — RCOL v3 Meshes

Both wrap their geometry and material chunks inside an **RCOL v3** container:
- Header (`20` B): `version: u32 (3)`, `public_count: u32`, `unused: u32`, `external_count: u32`, `internal_count: u32`
- Followed by `public_count` TGIs (`16` B each), `external_count` TGIs (`16` B each), `internal_count` chunk TGIs (`16` B each), and the `internal_count` `(offset: u32, size: u32)` chunk table.

### Observed Internal Chunk Tags & Versions
| Tag | Resource Type | Chunk Version | Role |
|---|---|---|---|
| `MODL` / `MLOD` | `0x01661233` / `0x01D10F34` | — | Root model/LOD descriptor (bounding box, LOD index, submesh refs) |
| `VRTF` | `0x01D0E75D` | `0x2` | Vertex format declaration (`24` B) |
| `VBUF` | `0x01D0E723` | `0x101` | Interleaved vertex buffer |
| `IBUF` | `0x01D0E6FB` | `0x2` | Triangle index buffer |
| `MATD` | `0x01D0E70F` | `0x103` | Material definition (`172` B, shader/param refs) |
| `MTST` / `SKIN` | — | — | Material state set / skinning palette (when present) |

### Verified Samples (`ClientDeltaBuild0.package`)
- **`MODL` `I=0xb8ed509e1816ded0`** (`35,728` B decompressed, RCOL v3, `pub=2, ext=1, int=8`):
  - `VBUF` `v0x101` `@0x00584` (`28,536` B)
  - `IBUF` `v0x2` `@0x074fc` (`5,572` B)
  - `MATD` `v0x103` `@0x08ac0` (`172` B)
- **`MLOD` `I=0x2e26d32b1018acd5`** (`2,032` B decompressed, RCOL v3, `pub=1, ext=0, int=7`):
  - `VRTF` `v0x2` `@0x00420` (`24` B)
  - `VBUF` `v0x101` `@0x00438` (`424` B)
  - `IBUF` `v0x2` `@0x005e0` (`328` B)
  - `MATD` `v0x103` `@0x00728` (`172` B)

---

## 3. `CASP` (`0x034AEECB`) — Create-A-Sim Part Definition

### Header Layout (Version `52` / `0x34`)
- `+0x00`: `version: u32` (`52` / `0x34` in patch `1.130.87`)
- `+0x04`: `tgi_offset: u32` (relative to `+0x08` → `tgi_table_abs = 8 + tgi_offset`)
- `+0x08`: `preset_count: u32`
- `+0x0c`: `name_len: u8` + UTF-16BE `part_name`
- Body: age/gender/body-type flags, swatch colors, tags, LOD/mesh/material indices referencing the trailing TGI table (`u8 count` + `count × (type: u32, group: u32, instance: u64)`), linking to `GEOM`, `RLE2`, `LRLE`, and `STBL` keys.

### Verified Samples (`ClientDeltaBuild0.package`)
- `I=0x000000000007d39a` (`679` B, `ver=52`): `ymShoes_EV007Boots_SolidPink`, `tgi_cnt=10`
- `I=0x000000000007d3d0` (`685` B, `ver=52`): `ymShoes_EV007Boots_BlackBrownLt`, `tgi_cnt=10`

---

## 4. `RLE2` (`0x3453CF95`) & `LRLE` (`0x2BC04EDF`) — Compressed CAS Textures

### `RLE2` (`15,432` active entries, DXT5/BC3 Run-Length Encoded)
**Header (`16` B, little-endian):**
- `+0x00`: `fmt: char[4]` (`"DXT5"`)
- `+0x04`: `tag: char[4]` (`"RLE2"`)
- `+0x08`: `width: u16`
- `+0x0a`: `height: u16`
- `+0x0c`: `mip_count: u16`
- `+0x0e`: `reserved: u16` (`0`)

**Mip Table (`mip_count × 20` B):**
Each mip header stores 5 `u32` absolute offsets splitting DXT5 4×4 blocks into 4 parallel streams:
`(off_cmd, off_alpha0, off_alpha1, off_rgb0, off_rgb1)`
- Command words are `u16`: `op = word & 0x3` (transparent / opaque / translucent / copy), `count = word >> 2` (number of 4×4 blocks).

**Verified Decode Check (`ClientDeltaBuild6.package`, `I=0xd289abe87e976203`):**
- `fmt = "DXT5"`, `tag = "RLE2"`, **`1024×2048`**, **`12` mips**, `40,176` B decompressed.
- `mip[0]` header: `cmd=0x100, alpha0=0x270, alpha1=0x48f8, rgb0=0x8f80, rgb1=0x92dc`.
- Decoded command block count: **`174,765` blocks** — **exact** match to the full 12-mip chain (`131,072 + 32,768 + 8,192 + 2,048 + 512 + 128 + 32 + 8 + 2 + 1 + 1 + 1 = 174,765` 4×4 DXT5 blocks!).

### `LRLE` (`4,714` active entries, Indexed/RLE Texture v0)
**Header (`16` B, little-endian):**
- `+0x00`: `magic: char[4]` (`"LRLE"`)
- `+0x04`: `version: u32` (`0`)
- `+0x08`: `width: u16`
- `+0x0a`: `height: u16`
- `+0x0c`: `mip_count: u32`
- Followed by `mip_count` `u32` relative mip offsets (e.g., `ClientDeltaBuild6.package` `I=0x8d8b43462e5163c0`: `1024×2048`, `9` mips, `17,071` B decompressed; offsets `0x0, 0x2e4e, 0x3bb4, 0x3fb2, 0x4125, 0x41c3, ...`).

---

## 5. Companion Sanity Fixes Applied
- [precomp_data_format.md](file:///Users/kyle/OpenTS4-RS/research/precomp_data_format.md): fixed `"Identical structs (6)"` → `"Identical structs (7)"`.
- [simulation_native_modules.md](file:///Users/kyle/OpenTS4-RS/research/simulation_native_modules.md): added explicit note that `_cmsg` and `_routing` do **not** exist in shipping binaries (verified via live probe).
