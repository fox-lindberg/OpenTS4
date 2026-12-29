# The Sims 4 `COMBINED_TUNING` (`0x62E94D38`) Binary Format & Loader (Patch `1.130.87`)

Read-only specification of the **`COMBINED_TUNING` (`0x62E94D38`)** resource format — both the modern binary **`PackedXmlDocument`** (`DATA` v`0x0101`) used in patch `1.130.87` and the legacy plain-XML `<combined>` format in base `SimulationFullBuild0.package` — plus how `core.zip:sims4/tuning/merged_tuning_manager.py` loads it.

**Tool:** [inspect_combined_tuning.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_combined_tuning.py) (reuses [inspect_dbpf.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_dbpf.py) and [inspect_simdata.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_simdata.py); strictly read-only)

---

## 1. Resource Locations & Version Split

All inspected `0x62E94D38` resources use DBPF **`zlib` (`0x5A42`)** compression.

| Archive | Group / Instance | Stored | Decompressed | Format |
|---|---|---:|---:|---|
| `SimulationFullBuild0.package` | `0x00000000` / `0xf1352e740c4710ba` | `2,908,466` B | `14,527,097` B | Legacy plain XML (`<combined>`) |
| `SimulationDeltaBuild0.package` | `0x00000000` / `0xf1352e740c4710ba` | `11,947,036` B | `32,476,562` B | Binary **`DATA` v`0x0101`** (`PackedXmlDocument`) |
| `SimulationPreload.package` | `0x00000000` / `0xf1352e740c4710ba` | `11,947,036` B | `32,476,562` B | Identical to `SimulationDeltaBuild0.package` |
| `Delta/EP01/SimulationDeltaBuild0.package` | `0x00000003` / `0xe23bb17404760cfa` | `1,481,689` B | `4,123,682` B | Binary **`DATA` v`0x0101`** (`PackedXmlDocument`) |

> **Per-pack `Group` IDs:** Base game uses `group = 0x00000000`; `EP01` uses `group = 0x00000003` (and offsets its `<g>` merged-node index `x` starting at **`3000000`** so pack deduplication references never collide with base game indices).

---

## 2. Binary `PackedXmlDocument` Format (`DATA` v`0x0101`)

It is **the exact same self-relative EA `DATA` v`0x0101` container** documented in [precomp_data_format.md](file:///Users/kyle/OpenTS4-RS/research/precomp_data_format.md) and [dbpf_payload_formats.md](file:///Users/kyle/OpenTS4-RS/research/dbpf_payload_formats.md), with only **3 schemas** and **7 tables**:

### Schemas
1. **`PackedXmlDocument` (`0x14` B, 4 fields):**
   - `+0x00`: `first_element` (`i32` self-relative ptr)
   - `+0x04`: `top_element` (`i32` self-relative ptr to root `<combined>` `PackedXmlNode`)
   - `+0x08`: `element_count` (`u32`)
   - `+0x0c`: `string_table` (`rel_array(ptr: i32, count: u32)` pointing to table `[5]`)
2. **`PackedXmlNode` (`0x0c` B, 3 fields):**
   - `+0x00`: `text` (`u32` index into `string_table`: tag name for element nodes, text content for leaf text nodes)
   - `+0x04`: `attrs` (`i32` self-relative ptr to `0x80000000`-terminated array of self-relative `i32` ptrs to `PackedXmlAttribute` — `0x80000000` if empty)
   - `+0x08`: `children` (`i32` self-relative ptr to `0x80000000`-terminated array of self-relative `i32` ptrs to `PackedXmlNode` — `0x80000000` if empty)
3. **`PackedXmlAttribute` (`0x08` B, 2 fields):**
   - `+0x00`: `name` (`u32` index into `string_table`)
   - `+0x04`: `value` (`u32` index into `string_table`)

### Tables (`Base Delta 1.130.87` vs. `EP01 Delta`)
| Idx | Schema / Role | Elem Size | Base Delta Count | EP01 Delta Count |
|---:|---|---:|---:|---:|
| 0 | `PackedXmlDocument` (`0xcebe54d9`) | `0x14` B | `1` | `1` |
| 1 | `PackedXmlNode` | `0x0c` B | `969,795` | `123,934` |
| 2 | `PackedXmlAttribute` | `0x08` B | `226,774` | `28,820` |
| 3 | Child node self-rel pointer pool | `0x04` B | `2,302,123` | `286,539` |
| 4 | Attribute self-rel pointer pool | `0x04` B | `853,085` | `115,082` |
| 5 | `string_table` (self-rel `i32` string ptrs) | `0x04` B | `331,804` | `41,939` |
| 6 | UTF-8 string byte pool | `0x01` B | `5,076,069` B | `630,964` B |

---

## 3. Content Inventory & Evolution

| Metric | `FullBuild0` (Legacy XML) | `DeltaBuild0` (Patch `1.130.87`) | `EP01 Delta` |
|---|---:|---:|---:|
| `<g>` merged/dedup nodes | `29,541` | **`102,111`** | `14,078` |
| `<I>` tuning instances | `20,351` | **`47,198`** | `5,163` |
| `<M>` module tuning nodes | `167` | **`447`** | `0` |
| `<R>` resource type groups | — | **`122`** | `62` |

- **Top `<R>` types in `DeltaBuild0`:** `interaction` (`8,252`), `action` (`5,903`), `buff` (`4,695`), `object_state` (`3,244`), `snippet` (`2,651`), `recipe` (`2,310`), `animation` (`2,119`), `situation_goal` (`2,026`), `object` (`1,928`), `tutorial_tip` (`994`), `objective` (`982`), `statistic` (`917`).
- **Top `<I>` classes in `DeltaBuild0`:** `LootActions` (`5,581`), `Buff` (`4,680`), `SuperInteraction` (`3,151`), `AnimationElement` (`2,045`), `GameObject` (`1,818`), `ObjectStateValue` (`1,757`), `SocialMixerInteraction` (`1,054`), `MixerInteraction` (`1,042`), `Objective` (`982`), `TestSetInstance` (`831`), `Recipe` (`717`), `MusicTrack` (`715`).

### Sample Decoded Entries
- **Base `<I>` (`Automation`):**
  ```xml
  <I c="Automation" i="Automation" m="automation" n="Automation" s="6033337089883832568">r</I>
  ```
- **Base `<M>` (`wills.will_service`):**
  ```xml
  <M n="wills.will_service" s="4098638083903083621"><C n="WillService"><T n="ACTIVE_HOUSEHOLD_WILL_HEADER_TEXT">0x740979CE</T> <T n="ACTIVE_SIM_WILL_TEXT">0x69285A4</T> <r n="DELIVER_WILL_DELAY" x="3241"/> ...</C></M>
  ```
- **EP01 `<I>` (`EP01_AW_HSV_Tuning_Set01`, note pack-scoped ref `x="3000000"`):**
  ```xml
  <I c="Renderer.HsvTweakerSettings" i="HsvTweakerSettings" m="client.renderer" n="EP01_AW_HSV_Tuning_Set01" s="10180989079631431860"><r n="mbEnabled" x="3000000"/> <L n="mTimeBasedSettingsVector">...</L></I>
  ```

---

## 4. Python Loader (`core.zip:sims4/tuning/merged_tuning_manager.py`)

`MergedTuningManager` manages all `COMBINED_TUNING` loading:
1. `load()` calls `get_all_resources_of_type(Types.COMBINED_TUNING)` (skipping any packs in `_skip_packs`).
2. `_load_combined_file_by_key()` loads raw bytes via `ResourceLoader.load_raw()`.
3. Checks **`_tuning.is_binary_merged_tuning(raw_tuning_file)`** (the single-method native C++ module in `Simulation_x64.dll`, RVA `0xac90a0`):
   - **If binary (`DATA` v`0x0101`):** wraps it in `_tuning.BinaryTuning` (appended to `binxml_list` to keep the native backing buffer alive!) and walks `root` directly with ElementTree-compatible API.
   - **If plain XML:** falls back to `ET.parse()`.
4. `_load_merged_file()` indexes `<g s="merged">` children by `x` (`MergedTuningAttr.Index`) into `indexed_tunables`, and `_load_res_node()` indexes `<R>` → `<I>`/`<M>` nodes by `(res_type, res_id)` into `_tuning_resources` and `res_id_group_map`.
5. **Mods / loose XML overrides:** Tracked separately via `local_key_map` (`register_change` / `local_key_exists`) and `local_deleted_key_map` (`deleted_local_key_exists`), so `get_all_res_ids()` merges combined-tuning IDs with loose override/deleted sets.
6. **Hot-loading:** `prepare_hot_load_unload()` handles dynamic pack mounting/unmounting.

---

## 5. Takeaways for OpenTS4-RS
- **One `DATA` reader now covers three major subsystems:** `.precomp` shaders, `SIMDATA` tuning tables, AND binary `COMBINED_TUNING` (`PackedXmlDocument`) — all use the exact same self-relative `DATA` v`0x0101` container!
- **`PackedXmlDocument` is trivial to implement in Rust:** Only 3 tiny structs (`0x14`, `0x0c`, `0x08` B), a `0x80000000` sentinel for pointer lists, and a UTF-8 string table — no XML parser needed at startup for shipped game data.
