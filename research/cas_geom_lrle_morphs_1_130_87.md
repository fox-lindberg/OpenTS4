# CAS Geometry, `LRLE` Textures & Morph Deformers (Patch `1.130.87`)

Read-only binary specification of **`GEOM` (`0x015A1849`)**, **`LRLE` (`0x2BC04EDF`)**, **`DMAP` (`0xDB43E069`)**, **`BGEO` (`0x067CAA11`)**, **`BOND` (`0x0355E0A6`)**, and **`SMOD` (`0xC5F6763E`)**, plus end-to-end **`CASP` v52 (`0x034AEECB`)** cross-checks across the SHA-256 identical macOS `ClientDeltaBuild*.package` / `ClientFullBuild*.package` archives.

**Tool:** [inspect_cas_geom_morphs.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_cas_geom_morphs.py) (strictly read-only)
**Companion doc:** [geometry_cas_textures.md](file:///Users/kyle/OpenTS4-RS/research/geometry_cas_textures.md) (`MODL`, `MLOD`, `CASP`, `RLE2`)

---

## 1. Active Resource Counts & Version Splits

| Format | Type ID | `FullBuild` Count | `FullBuild` Ver | `DeltaBuild` Count | `DeltaBuild` Ver |
|---|---|---:|---|---:|---|
| **`GEOM`** | `0x015A1849` | `7,164` (`Full0`) | RCOL v3 / chunk **`v12`** | **`19,710`** (`Delta0`) | RCOL v3 / chunk **`v15`** |
| **`LRLE`** | `0x2BC04EDF` | **`0`** | *(added post-launch)* | **`4,714`** (`Delta6–8`) | **`v0` (`44%`) & `V002` (`55%`)** |
| **`RLE2`** | `0x3453CF95` | `8,256` (`Full6–8`) | `DXT5`/`RLE2` | **`15,432`** (`Delta6–8`) | `DXT5`/`RLE2` |
| **`DMAP`** | `0xDB43E069` | `250` (`Full0`) | **`v5`** (`200/200`) | **`306`** (`Delta0`) | **`v7` (`187/200`), `v9` (`13/200`)** |
| **`BGEO`** | `0x067CAA11` | `537` (`Full0`) | RCOL v3 | **`1,046`** (`Delta0`) | RCOL v3 (`b"BGEO"` chunk) |
| **`BOND`** | `0x0355E0A6` | `103` (`Full0`) | RCOL v3 | **`267`** (`Delta0`) | RCOL v3 |
| **`SMOD`** | `0xC5F6763E` | `276` (`Full0`) | RCOL v3 | **`683`** (`Delta0`) | RCOL v3 (`ext[0] → BGEO`) |
| **`CASP`** | `0x034AEECB` | `7,069` (`Full0`) | — | **`25,790`** (`Delta0`) | **`v52` (`0x34`)** |

---

## 2. `GEOM` (`0x015A1849`) — CAS Skinned Mesh (RCOL v3, `v12` → `v15`)

Verified **`250 / 250`** clean parses in `ClientFullBuild0.package` (`v12`) and **`250 / 250`** in `ClientDeltaBuild0.package` (`v15`), zero failures.

### Chunk Layout (`little-endian`)
1. **Header (`16` B):** `tag` (`"GEOM"`), `chunk_ver: u32` (`12` base / `15` delta), `tgi_off: u32` (relative to `+0x0c`), `tgi_sz: u32`
2. **Embedded Shader / `MTNF`:** `embedded_id: u32` + if non-zero: `mtnf_len: u32` + `mtnf_len` B shader parameter block
3. **Vertex Header (`16` B):** `merge_group: u32`, `sort_order: u32`, `num_verts: u32`, `num_fmts: u32`
4. **Vertex Format Table (`num_fmts × 9` B):** `(datatype: u32, sub_type: u32, byte_size: u8)`
   - Verified **`64` B/vertex** standard layout (`8` attributes):
     `Position (1, 12B)` · `Normal (2, 12B)` · `UV0 (3, 8B)` · `UV1 (3, 8B)` · `Color (7, 4B)` · `BoneAssignment (4, 4B)` · `Weights (5, 4B)` · `TangentNormal (6, 12B)`
5. **Vertex Buffer:** `num_verts × stride` bytes
6. **Face Index Buffer:** `num_face_point_lists: u32` (`1`), `bytes_per_index: u8` (`2` → `u16`), `num_face_points: u32`, followed by triangle indices
7. **Bone Hash Palette & TGI Table:** `u32[]` lowercase FNV-1 bone hashes immediately preceding `tgi_abs = 12 + tgi_off` (`u32 tgi_count` + `tgi_count × 16` B TGIs)

### Verified Samples
- **`ClientFullBuild0` `I=0xe647b5b6ce7be6df`:** `v12`, `52,943` B chunk, `543` verts, `64` B stride, `tgi_cnt=3`
- **`ClientDeltaBuild0` `I=0x7024ff35ad9a3373`:** `v15`, `216,201` B chunk, `2,010` verts, `64` B stride, `num_face_points=6,084` (`2,028` triangles, `u16` indices), `tgi_cnt=3` (`@216149`, `216,149 + 52 = 216,201` exact), bone hashes (`0x052927ba`, `0x3975ac70`, `0x403a4e5a`, `0x8cf53682`, `0x678a9484`, ...)

---

## 3. `LRLE` (`0x2BC04EDF`) — Post-Launch Indexed/RLE Texture (`v0` & `V002`)

Absent from `ClientFullBuild6–8` (`0` entries); **`4,714`** active entries in `ClientDeltaBuild6–8` (`1,515 + 1,675 + 1,524`).

### Header (`16` B, little-endian)
- `+0x00` (`char[4]`): `"LRLE"`
- `+0x04` (`u32`): **version** — **two distinct formats coexist!**
  - **`0x00000000` (`v0`, `44%` of sampled entries):** e.g., `I=0x8d8b43462e5163c0`, `1024×2048`, `9` mips, `17,071` B (`mip0 @ 52`, `11,854` B; starts `fcb2ab01 05354d20 ...`)
  - **`0x32303056` (`b"V002"`, `55%` of sampled entries):** e.g., `I=0xb9b775832a88438f`, `1024×2048`, `9` mips, `22,104` B (`mip0 @ 52`, `15,317` B; starts `69000000 00133a57 00133a58 ...` — 4-byte pixel table / BGRA stream)
- `+0x08` (`u16`): `width`
- `+0x0a` (`u16`): `height`
- `+0x0c` (`u32`): `mip_count`
- `+0x10` (`u32[mip_count]`): relative mip byte offsets from end of offset table (`16 + mip_count × 4`)

### `RLE2` Overlap Check
- **`0 / 5`** sampled `LRLE` entries shared an `instance_id` with any `RLE2` (`0x3453CF95`) texture (`LRLE` uses distinct TGIs and replaces `DXT5`/`RLE2` for newer CAS assets).

---

## 4. Morph Deformers: `DMAP`, `BGEO`, `BOND`, `SMOD`

### `DMAP` (`0xDB43E069`) — Deformer Map (`250` Full0 / `306` Delta0)
- **Version split:** `v5` in `Full0` (`200/200`) → **`v7` (`187/200`)** and **`v9` (`13/200`)** in `Delta0`.
- **Header (`little-endian`, raw binary — NOT RCOL):**
  - `+0x00`: `version: u32` (`5`, `7`, or `9`)
  - `+0x04`: `width: u32` (e.g., `160` in `Delta0` sample, `640` in `Full0` sample)
  - `+0x08`: `height: u32`
  - `+0x0c`: `age_gender: u32` (`0x00002078` = `8312`, adult male/female flags)
  - `+0x10`: `physique: u32` (`1` shape / `9` normal or region mask)
  - Followed by scanline row offsets & `UV1`-indexed delta vectors (shape + normal offsets).

### `BGEO` (`0x067CAA11`), `BOND` (`0x0355E0A6`), `SMOD` (`0xC5F6763E`) — All RCOL v3
- All three are wrapped in **RCOL v3** (`rcol_v=3, pub=1, icnt=1`, chunk table starts after `20 + (pub + ext) × 16` bytes — **not** `pub + ext + icnt`!).
- **`BGEO` (`537` Full0 / `1,046` Delta0):** `ext=0`, internal chunk tag **`b"BGEO"`** (`I=0x4d8c7df52a4076d0`, `39,192` B) holding head/face blend-geometry deltas across LODs.
- **`BOND` (`103` Full0 / `267` Delta0):** `ext=0`, chunk `@0x2c` (bone delta position/rotation/scale adjustments; `I=0xedff1d39c1e4139b`, `668` B).
- **`SMOD` (`276` Full0 / `683` Delta0):** `ext=1` — **external ref `[0]` points directly to its paired `BGEO` (`0x067CAA11`)** (e.g., `Full0` `I=0x6b7c8ffafd09161d` `SMOD` → `BGEO` `I=0x6b7c8ffafd09161d` sharing the exact same `instance_id`!).

---

## 5. End-to-End `CASP` v52 Cross-Check (`ClientDeltaBuild0` → `ClientDeltaBuild6–8`)

> **Important TGI order note:** `CASP` v52's trailing TGI table (`u8 count` at `8 + tgi_offset`) stores tuples in **`(instance: u64, group: u32, type: u32)`** order (`<QII`, **not** `(type, group, instance)`).

| `CASP` Instance | Ver | Name | `GEOM` (`0x015A1849`) | `RLE2` (`0x3453CF95`) |
|---|---:|---|---|---|
| `0x000000000007d39a` | `52` | `ymShoes_EV007Boots_SolidPink` | **`4` LODs** (`I=0x1c9bdd564d4e7343`) | `0xacd4514f267e892f` *(diffuse)*, `0xb34fa2f08648ea9b` *(shared)* |
| `0x000000000007d3d0` | `52` | `ymShoes_EV007Boots_BlackBrownLt` | **`4` LODs** *(same `I=0x1c9bdd564d4e7343`)* | `0x4fdcfa18bc772595` *(diffuse)*, `0xb34fa2f08648ea9b` *(shared)* |

Both swatches share all 4 `GEOM` LOD meshes and the shared specular/normal `RLE2`, swapping only the diffuse texture `instance_id`.
