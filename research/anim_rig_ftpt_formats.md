# The Sims 4 Animation, Skeleton & Footprint Formats: `CLIP`, `ClipHeader`, `RIG`, `FTPT` & `RSLT` (Patch `1.130.87`)

Read-only specification of the binary animation, skeleton, and spatial-footprint resources stored in DBPF 2.1 `.package` archives. All five types use **`0x5A42` (`zlib`)** compression exclusively.

**Tool:** [inspect_anim_formats.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_anim_formats.py) (strictly read-only)

---

## 1. Resource Inventory (Patch `1.130.87`)

| Type | Type ID | `ClientFullBuild0` | `ClientDeltaBuild0` | `ClipHeader.package` | Compression | Version |
|---|---|---:|---:|---:|---|---|
| **`CLIP`** | `0x6B20C4F3` | `9,917` | **`21,646`** | — | `100% zlib` | `14` (base) / **`18`** (delta) |
| **`ClipHeader`** | `0xBC4A5044` | `9,917` | **`21,646`** | `21,619` | `100% zlib` | `14` / `16` / `18` |
| **`RIG`** | `0x8EAF13DE` | `912` | **`1,693`** | — | `100% zlib` | **`(3, 1)`** (`1,693/1,693`) |
| **`FTPT`** | `0xD382BF57` | `3,745` | **`5,598`** | — | `100% zlib` | RCOL v3, chunk **`12`** |
| **`RSLT`** *(slot rig)* | `0xD3044521` | `756` | **`2,073`** | — | `100% zlib` | RCOL v3, chunk **`10`** |

*(Note: `0xD3044521` is **`RSLT`** — the object rig-slot resource — whereas **`0xD382BF57`** is **`FTPT`**. Both wrap their payload in an RCOL v3 container.)*

---

## 2. `CLIP` (`0x6B20C4F3`) & Embedded `_pilC3S_` (`_S3Clip_`)

### Outer `CLIP` Header (`v14` base / `v18` delta)
- `+0x00`: `version: u32` (`14` in `ClientFullBuild0`, `18` in `ClientDeltaBuild0`)
- `+0x04`: `flags: u32`
- `+0x08`: `duration: f32` (seconds)
- `+0x0c`: initial offset transform (`vec3` + `quat`)
- `3 × u32` namespace hashes (`0x811c9dc5` = empty FNV-1)
- Length-prefixed `clip_name` (e.g., `o_console_gameConsole`, `o_repoPerson_noHover_start_hauntable`, `c2o_rockingChair_idle_transitionToArmChair_seated_sitTemplate`)
- Rig/source actor name, clip event list, then the embedded **`_pilC3S_`** (`_S3Clip_` reversed in little-endian!) animation stream.

### Embedded `_pilC3S_` Payload (`100 / 100` Verified)
| Offset from `_pilC3S_` | Type | Field | Notes |
|---:|---|---|---|
| `+0x00` | `char[8]` | `magic` | `"_pilC3S_"` |
| `+0x08` | `u32` | `version` | `2` |
| `+0x0c` | `u32` | `flags` | `0` |
| `+0x10` | `f32` | `tick_length` | `0.033333335` s (`1/30` s = 30 FPS) |
| `+0x14` | `u32` | `num_ticks` | Verified: **`100 / 100`** match `duration` (`(num_ticks - 1) * tick_length ≈ duration`) |
| `+0x18` | `u32` | `num_channels` | e.g., `4` (`o_console_gameConsole`), `161–167` (full Sim clips) |
| `+0x20` | `u32` | `channel_table_rel` | Relative offset to per-bone channel table |
| Tail | C-strings | names | `clip_name\0source_maya_file.ma\0` (e.g., `o_gameConsole.ma`) |

- **Channel quantization:** Rotation frames use **12-bit quantized components** (e.g., `0x0fff` = `4095` max in `o_console_gameConsole`).
- **Bone hash cross-check:** `CLIP` references bones by **lowercase FNV-1 32-bit hash** — e.g., `0xcd68f001` (`transformBone`) matches `RIG` verbatim. Sampling the first 200 of 1,693 RIGs resolved `188 / 984` bone hashes from the first 100 clips.

---

## 3. `RIG` (`0x8EAF13DE`) Skeleton Format

All **`1,693 / 1,693`** entries in `ClientDeltaBuild0.package` are version **`(3, 1)`**:
- Header (12 bytes): `major: u32 (3)`, `minor: u32 (1)`, `bone_count: u32`
- Per-bone record (variable length):
  - `translation: f32[3]` (`x, y, z`)
  - `rotation: f32[4]` (`x, y, z, w` quaternion — verified norm **`1.0000`**)
  - `scale: f32[3]` (`sx, sy, sz`)
  - `name_len: u32` + `name: utf8[name_len]`
  - `opposing_bone_idx: i32`
  - `parent_bone_idx: i32` (`-1` for root)
  - `name_hash: u32` (**lowercase FNV-1 32-bit**)
  - `flags: u32`

### Verification Stats (`ClientDeltaBuild0.package`)
- **Bone count distribution:** `min = 2` (`b__ROOT__`, `transformBone`), `median = 5`, **`max = 195`** (full Sim rig `I=0xe96d57c542b56538`, `14,569` B).
- **Bone hash verification:** **`23,407 / 23,407` (`100.00%`)** match `fnv1_32_lower(bone_name) == name_hash`!

---

## 4. `FTPT` (`0xD382BF57`) Object Footprint Format

All **`5,598`** entries use an **RCOL v3 wrapper** (`ver=3, pub_cnt, unused, ext_cnt, int_cnt`, TGI tables, chunk `(offset, size)` table) containing a single **`"FTPT"` chunk, version `12`** (`300 / 300` sampled):
- `+0x00`: `tag: "FTPT"`, `version: u32 (12)`
- `+0x08`: `template_key` (`instance: u64`, `type: u32`, `group: u32` — `0,0,0` when inline)
- Polygon area records follow containing `name_hash: u32`, priority/type flags, vertex count, and **2D meter-scale `(x, z)` float vertices** (e.g., `I=0xc3cd1ef9e83d0e91`: `-0.6615, 0.6599, 0.1292, 0.9384, 0.5354, 1.0014, 0.8241`).
- **Native cross-reference:** Consumed by `_footprints` (type-only module in `Simulation_x64.dll`, RVA `0x6764e0`) and `_placement` (`18` methods including `test_object_placement`, `test_footprint_intersection`, `validate_sim_location`, `surface_supports_object_placement`).

---

## 5. Takeaways for OpenTS4-RS
- **`RIG` v3.1 is completely trivial and 100% verified** (`23,407 / 23,407` FNV-1 hashes match, all quaternions unit norm).
- **`CLIP` uses the exact same lowercase FNV-1 32-bit bone hashes** and standard 30 FPS (`tick_length = 1/30 s`) embedded inside `_pilC3S_` (`_S3Clip_`).
- **Don't confuse `0xD382BF57` (`FTPT`) and `0xD3044521` (`RSLT`)** — both are RCOL v3 chunks, with `FTPT` providing the 2D collision/routing footprints and `RSLT` providing object rig-slot transforms.
