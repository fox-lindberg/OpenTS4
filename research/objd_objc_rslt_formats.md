# The Sims 4 Object Definition, Catalog & Slot Formats: `OBJD`, `OBJC` & `RSLT` (Patch `1.130.87`)

Read-only binary specification of **`OBJD` (`0xC0DB5AE7`)**, **`OBJC` (`0x319E4F1D`)**, and **`RSLT` (`0xD3044521`)**, verified end-to-end across base and delta packages. All three types use DBPF **`zlib` (`0x5A42`)** compression exclusively.

**Tool:** [inspect_objd_rslt.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_objd_rslt.py) (strictly read-only; verified against the SHA-256 identical macOS DBPF archives)

---

## 1. Counts & `FullBuild0` vs. `DeltaBuild0` Version Split

| Format | Type ID | `FullBuild0` Count | `FullBuild0` Ver | `DeltaBuild0` Count | `DeltaBuild0` Ver |
|---|---|---:|---:|---:|---:|
| **`OBJD`** | `0xC0DB5AE7` | `10,667` | **`v2`** | **`18,731`** | **`v2`** |
| **`OBJC`** | `0x319E4F1D` | `10,567` | **`v24` (`0x18`)** | **`18,558`** | **`v26` (`0x1a`)** |
| **`RSLT`** | `0xD3044521` | `756` | RCOL v3 / chunk `v10` | **`2,073`** | RCOL v3 / chunk `v10` |

> **Key version split:** `OBJD` stayed at `v2` from launch through patch `1.130.87`, whereas **`OBJC` bumped from `v24` (`common_block v9`) to `v26` (`common_block v11`)**.

---

## 2. `OBJD` (`0xC0DB5AE7`) — Object Definition

Little-endian header + property stream:
- `+0x00`: `version: u16` (`2`)
- `+0x02`: `prop_stream_len: u32`
- `+0x06`: `name: u32 len + utf8` (e.g., `'littleLibrary_EV007EVR_set2'`)
- `tuning_name: u32 len + utf8` (e.g., `'object_EV007_LittleLibrary'`)
- `tuning_id: u64` (e.g., `476488` — maps directly to `<I s="476488">` in `COMBINED_TUNING`)
- Embedded TGI reference lists link the object to its client assets using `(instance: u64, type: u32, group: u32)` tuples:
  - `RIG` (`0x8EAF13DE`)
  - `RSLT` (`0xD3044521`) — typically shares the same `instance_id` as the `RIG`
  - `MODL` (`0x01661233`)
  - `FTPT` (`0xD382BF57`)

---

## 3. `OBJC` (`0x319E4F1D`) — Object Catalog

Shares the **exact same `instance_id`** as its matching `OBJD` (linking catalog metadata back to the simulation definition 1:1).

### Header Layout (`v24` base / `v26` delta, little-endian)
| Offset | Type | Field | Example (`littleLibrary_EV007EVR_set2`) |
|---:|---|---|---|
| `+0x00` | `u32` | `version` | `26` (`0x1a`; `24` in `FullBuild0`) |
| `+0x04` | `u32` | `common_block_version` | `11` (`9` in `FullBuild0`) |
| `+0x08` | `u32` | `name_stbl_hash` | `0xe4b9a543` (`STBL` key) |
| `+0x0c` | `u32` | `desc_stbl_hash` | `0x06eb8c8c` (`STBL` key) |
| `+0x10` | `u32` | `price` | `250` (`0xfa` Simoleons) |

Followed by category/room/function flags, swatch colors, variant hash, pack ID, and thumbnail/tag arrays.

---

## 4. `RSLT` (`0xD3044521`) — Slot Rig (RCOL v3, Chunk `v10`)

Wraps a single `"RSLT"` chunk inside an RCOL v3 container (`2,073` entries in `ClientDeltaBuild0.package`):

### Chunk Header (`28` B, little-endian)
| Offset | Type | Field |
|---:|---|---|
| `+0x00` | `char[4]` | `tag` (`"RSLT"`) |
| `+0x04` | `u32` | `version` (`10`) |
| `+0x08` | `u32` | `route_slot_count` |
| `+0x0c` | `u32` | `container_slot_count` |
| `+0x10` | `u32` | `effect_slot_count` |
| `+0x14` | `u32` | `ik_target_slot_count` |
| `+0x18` | `u32` | `cone_slot_count` |

Each category stores parallel arrays of:
- `slot_name_hash: u32` (lowercase FNV-1 32-bit)
- `bone_hash: u32` (lowercase FNV-1 32-bit referencing `RIG`)
- flags / slot type metadata
- `3×4` row-major float transform matrices (`48` B each)

### Verified Counts & Bone Hash Check (first `200` `RSLT` entries)
- Slot totals: **`container = 631`**, **`effect = 257`**, **`ik_target = 189`**, **`route = 19`**, **`cone = 0`**
- Route bone hash check against first `250` `RIG`s: **`18 / 19` (`94.7%`)** resolved verbatim.
- Sample `RSLT` `I=0x555e3f9a4e35cc49` (`4,340` B chunk): `container=59`, `effect=1` (matches `RIG 3.1` `I=0x555e3f9a4e35cc49`, `68` bones, from our earlier `opents4-cli rig-info` smoke test!).

---

## 5. End-to-End Object Cross-Check (`SimulationDeltaBuild0` → `ClientDeltaBuild0`)

| `OBJD` / `OBJC` Instance | Name | `OBJD` | `OBJC` | Linked Client TGIs |
|---|---|---|---|---|
| `0x000000000007d3ed` | `littleLibrary_EV007EVR_set2` | `v2`, tuning `object_EV007_LittleLibrary` (`476488`), `353` B | `v26` (`common_v11`), `price=250`, `name_stbl=0xe4b9a543`, `desc_stbl=0x06eb8c8c`, `246` B | `RIG`/`RSLT`: `0xc57338f9ce6890f1`, `MODL`: `0xe7e077fc1c2460a7`, `FTPT`: `0xc55064a1ce3fadf1` |
| `0x000000000007d3ee` | `littleLibrary_EV007EVR_set3` | `v2`, tuning `476488`, `353` B | `v26` (`common_v11`), `price=250`, `name_stbl=0xe4b9a543`, `246` B | Same `RIG`/`RSLT`/`MODL`/`FTPT` (swatch variant) |
| `0x000000000007d3ef` | `littleLibrary_EV007EVR_set4` | `v2`, tuning `476488`, `353` B | `v26` (`common_v11`), `price=250`, `name_stbl=0xe4b9a543`, `246` B | Same `RIG`/`RSLT`/`MODL`/`FTPT` (swatch variant) |
