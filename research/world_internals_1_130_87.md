# The Sims 4 `.world` Archive Internals (Patch `1.130.87`)

Read-only binary inspection of all **`18`** base `.world` archives under `Data/Shared/Worlds/Areas/` (`GD_GardenSuburbs_01_LL.world` Willow Creek, `SO_*` Oasis Springs, `BG_*` Newcrest, and `CAS_GCW.world`).

**Tool:** [inspect_world_internals.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_world_internals.py) (strictly read-only; reuses `inspect_dbpf.py` and `inspect_simdata.py` RefPack/QFS decoder)

---

## 1. Summary Table Across All `18` Base `.world` Archives

| Type ID | Role | Entries | Worlds | DBPF Compression | Version / First `u32` | Decomp Size (min / p50 / max) |
|---|---|---:|---:|---|---|---|
| **`0xAE39399F`** | Terrain Mesh Resource | `682` | `18 / 18` | `100%` RefPack (`0xFFFF`) | **`0x200` (`512`)** (`682/682`) | `176 / 6,060 / 122,646` B |
| **`0x033B2B66`** | World/Terrain RCOL Meta | `341` | `18 / 18` | `100%` RefPack (`0xFFFF`) | **`v1`** (`341/341`, RCOL v1) | `222 / 12,020 / 98,626` B |
| **`0x19301120`** | `WCLR` World Color Timeline | `18` | `18 / 18` | `100%` RefPack (`0xFFFF`) | **`v14` (`0x0E`)** (`18/18`) | `4,124 / 14,344 / 16,904` B |
| **`0x9063660E`** | World Version Stub *(not splines)* | `18` | `18 / 18` | `100%` uncompressed (`0x0000`) | **`8`** (`18/18`) | `4 / 4 / 4` B |
| **`0xE0ED7129`** | World Transform / Instance List | `18` | `18 / 18` | `17` RefPack + `1` raw | **`count`** (`2`–`18` records) | `4 / 732 / 940` B |
| **`0xBC80ED59`** | World Sun / Lighting Params | `18` | `18 / 18` | `100%` uncompressed (`0x0000`) | **`v3`** (`18/18`) | `32 / 32 / 32` B |

---

## 2. Detailed Binary Layouts

### 2.1 `0xAE39399F` — Terrain Mesh (`682` entries, `100%` `v0x200`)
Little-endian header (`20` B):
- `+0x00` (`u32`): `version` (`0x00000200` / `512` across all `682/682` entries)
- `+0x04` (`u32`): `vertex_count` (e.g., `129` in `BG_Engagement_01`, `1,461` in `GD_GardenSuburbs_01_LL`)
- `+0x08` (`u32`): `index_count` (e.g., `699`, `8,334`)
- `+0x0c` (`u32`): `extra_count`
- `+0x10` (`u32`): `flags_or_lod`
- Followed by packed vertex arrays and triangle indices.

### 2.2 `0x033B2B66` — World / Terrain RCOL v1 Metadata (`341` entries, `100%` `v1`)
Wrapped in an **RCOL v1** container (`pub=1, ext=0, icnt=1`, self-type `0x033B2B66` at `+0x1c`, chunk offset `@0x30`, chunk length at `+0x2c`).
- **Cross-check with `0xAE39399F`:** In `GD_GardenSuburbs_01_LL.world` (`I=0x0`), `0x033B2B66` embeds **`vertex_count = 1,461` (`0x5b5`)** — matching `0xAE39399F` (`I=0x0`) verbatim!

### 2.3 `0x19301120` — `WCLR` World Color Timeline (`18` singletons, `100%` `v14`)
Little-endian header (`16` B):
- `+0x00` (`u32`): `version` (`14` / `0x0E` in all `18/18` worlds)
- `+0x04` (`u32`): `section_count` (`4`)
- `+0x08` (`u32`): `entry_count` (`16`)
- `+0x0c` (`u32`): `sub_count` (`15`)
- Followed by float time-of-day / sun / moon / sky / ambient / fog color curves (e.g., `48.188, 37.145, 101.898, 64.0`).

### 2.4 `0x9063660E` — 4-Byte Version Stub (`18` singletons, Surprise!)
- **Not** roads, walkways, or navmesh splines: in **all `18/18`** base `.world` archives it is an uncompressed **4-byte `u32 = 8` (`08 00 00 00`)**.

### 2.5 `0xE0ED7129` — World Placed Instance / Transform Array (`18` singletons)
- `+0x00` (`u32`): **`record_count`** (not a version header; `14` in `BG_Engagement_01`, `15` in `GD_GardenSuburbs_01_LL`, `2`–`18` across worlds; `1` empty `4` B raw stub).
- Each **`52`-byte** record encodes:
  - `id_or_guid: u64` (e.g., `0xffffffffd4ef8156`)
  - `lot_or_ref_id: u32` (e.g., `25267` = `0x62b3`, `25269` = `0x62b5`)
  - `reserved: u64` (`0`)
  - `transform_floats`: quaternion/orientation + world `(x, y, z)` + `scale` (e.g., `GD_GardenSuburbs_01_LL` rec[0]: `pos=(252.77, 149.95, 149.85)`, `scale=1.0`, `qw≈1.0`).

### 2.6 `0xBC80ED59` — World Sun / Lighting Singleton (`18` singletons, `32` B exact)
Fixed 8-word little-endian struct (`32` B in all `18/18` worlds):
| Offset | Type | Field | `BG_Engagement_01` | `GD_GardenSuburbs_01_LL` |
|---:|---|---|---:|---:|
| `+0x00` | `u32` | `version` | `3` | `3` |
| `+0x04` | `f32` | `param_a` (pitch/sun) | `0.200` | `0.116` |
| `+0x08` | `f32` | `param_b` (yaw/angle) | `-0.449` | `2.743` |
| `+0x0c` | `f32` | `color_r` / coeff | `22.086` | `22.086` |
| `+0x10` | `f32` | `color_g` / coeff | `16.565` | `16.565` |
| `+0x14` | `f32` | `color_b` / coeff | `27.608` | `27.608` |
| `+0x18` | `f32` | `range_or_scale` | `64.000` | `64.000` |
| `+0x1c` | `u32` | `reserved` | `0` | `0` |

---

## 3. Complete Resource Type Census (`18` Base `.world` Archives)
`31` distinct resource Type IDs appear across the 18 base `.world` files (top counts: `0x00B2D882` DDS/texture `2,685`, `0xAE39399F` Terrain Mesh `682`, `0x033B2B66` RCOL v1 Meta `341`, `0x91568FD8` `167`, `0x12952634` `167`, `0xAEE860E4` `24`, plus `21` per-world singletons occurring `18/18` times, `0xA4BA8645` `15`, `0xD04FA861` `15`, `0xFA25B7DE` `13`, `0x153D2219` `2`).
