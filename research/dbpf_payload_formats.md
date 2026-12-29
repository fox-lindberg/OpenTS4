# The Sims 4 Core DBPF Payload Formats: `SIMDATA`, `STBL` & `.world` Areas (Patch `1.130.87`)

Read-only specification of the three main payload formats stored inside DBPF 2.1 `.package` archives: **`SIMDATA` (`0x545AC67A`)**, **`STBL` (`0x220557DA`)**, and **`Data/Shared/Worlds/Areas/*.world`**.

**Tool:** [inspect_simdata.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_simdata.py) (reuses [inspect_dbpf.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_dbpf.py), includes a pure-Python EA RefPack/QFS decompressor; strictly read-only)

---

## 1. `SIMDATA` (`0x545AC67A`) — EA `DATA` Container

`SIMDATA` uses the **exact same self-relative EA `DATA` binary container** documented in [precomp_data_format.md](file:///Users/kyle/OpenTS4-RS/research/precomp_data_format.md):
- Header: `magic = "DATA"`, `version` (`u32`), `table_dir_rel` (`i32` rel to `0x08`), `table_count` (`u32`), `schema_dir_rel` (`i32` rel to `0x10`), `schema_count` (`u32`).
- 28-byte table directory entries, 24-byte `SchemaDef` descriptors, 20-byte `FieldDef` descriptors, all pointers self-relative `i32`.

### Version Split: Base `FullBuild0` vs. Patch `DeltaBuild0`
| Archive | Total `SIMDATA` | Sampled | `DATA` Version | Unique Schemas (sample) | Top Schemas |
|---|---:|---:|---|---:|---|
| `SimulationFullBuild0.package` | `5,925` | `5,925` | **`0x0100`** (`5,925/5,925`) | `160` | `Buff` (`1,775`), `Objective` (`1,103`), `Commodity` (`421`), `TunableArrowData` (`421`), `ScreenSlam` (`259`), `SimReward` (`197`), `TutorialTipGroup` (`175`), `PieMenuCategory` (`165`), `SituationJob` (`141`), `Trait` (`141`) |
| `SimulationDeltaBuild0.package` | `21,945` | `2,000` | **`0x0101`** (`2,000/2,000`) | `122` | `Buff` (`882`), `LootActions` (`271`), `Objective` (`255`), `TunableTuple` (`87`), `GameObject` (`83`), `CasStoriesQuestion` (`54`), `ScenarioOutcome` (`48`), `Client_CASThumbnailCamera` (`35`), `RelationshipBit` (`33`), `PieMenuCategory` (`31`) |

- **Version parity:** Patch `1.130.87` `SIMDATA` entries use **`DATA` v`0x0101`** — identical to `Shaders_DX11.precomp` and `Shaders_Metal.precomp`. Legacy base entries use **`0x0100`**, so an OpenTS4-RS `DATA` reader should support both `0x0100` and `0x0101`.
- **Field type IDs:** `SIMDATA` uses the full range `0x00..0x15` (most common: `0x14`, `0x13`, `0x06`, `0x0a`, `0x0e`, `0x00`, `0x12`, `0x0d`, `0x08`, `0x0b`, `0x10`, `0x15`), a superset of the subset seen in `.precomp` (`0x03, 0x05, 0x06, 0x07, 0x0a, 0x0c, 0x0e`).

Sample decoded records:
- `FullBuild0`: `G=0x0017e8f6 I=0x00000000000122ae ver=0x100 sz=632B tbls=1(t0_rows=1) schemas=['Buff']`
- `DeltaBuild0`: `G=0x0017e8f6 I=0x0000000000009e7a ver=0x101 sz=682B tbls=2(t0_rows=1) schemas=['Buff']`
- `DeltaBuild0`: `G=0x00772e2b I=0x0000000000027e9c ver=0x101 sz=343B tbls=2(t0_rows=1) schemas=['LootActions']`

---

## 2. `STBL` (`0x220557DA`) — Localization String Table

Inspected from `Data/Client/Strings_ENG_US.package`:
- **Outer DBPF compression:** **`0xFFFF` (`internal_refpack` / EA QFS)** — *not* `zlib`.
- **Decompressed size:** `4,313,945` bytes (from `2,195,411` bytes stored).

### Binary Header (`0x00..0x15`, 21 bytes, little-endian)
| Offset | Type | Field | `Strings_ENG_US` Value |
|---:|---|---|---|
| `0x00` | `char[4]` | `magic` | `"STBL"` |
| `0x04` | `u16` | `version` | `5` |
| `0x06` | `u8` | `compressed_flag` | `0` |
| `0x07` | `u64` | `entry_count` | `58,467` |
| `0x0f` | `u16` | `reserved` | `0` |
| `0x11` | `u32` | `total_string_bytes` | `3,963,122` |

### Record Layout (repeated `entry_count` times)
- `key_hash: u32`
- `flags: u8` (`0x00` on samples)
- `length: u16`
- `utf8_bytes: [u8; length]`

### Verification & Stats
- **Parsed:** **`58,467 / 58,467`** (`end_pos = 4,313,945 == len(data)`, exact to the last byte).
- **String byte lengths:** `min = 0`, `max = 9,671`, `avg = 66.8` B.
- **Key hashes:** Keys are opaque 32-bit FNV-1 hashes of developer localization keys (not the display text itself — e.g., `'You are Offline.'` appears under two distinct keys `0xc58ddbf4` and `0x05347521`, and `'Join in on Fun!'` under `0xca65537e` and `0x1917405d`).
- Sample entries:
  - `0x07cdb929`: `'Lead Concept Artist - Backyard Stuff'`
  - `0x1e2db0c1`: `'Plumbobus'`
  - `0xed5b845b`: `'Peryllium'`
  - `0xfd842cb8`: `'Ozinate'`

---

## 3. `Data/Shared/Worlds/Areas/*.world` Inventory

All **`18`** base-game `.world` files are DBPF 2.1 archives totaling **`55,859,304` bytes** (~53.3 MB). Unlike `Simulation*.package` (which uses `zlib` `0x5A42`), **`.world` files use `0xFFFF` (`internal_refpack` / EA QFS) + `0x0000` (`uncompressed`) exclusively.**

| File | Size | Entries | Compression |
|---|---:|---:|---|
| `BG_Engagement_01.world` | `5,931,095` B | `442` | `refpack=422, uncomp=20` |
| `BG_Engagement_02.world` | `2,019,579` B | `148` | `refpack=128, uncomp=20` |
| `BG_Engagement_03.world` | `1,916,227` B | `146` | `refpack=126, uncomp=20` |
| `CAS_GCW.world` | `408,298` B | `61` | `refpack=46, uncomp=15` |
| `GD_GardenCommunity_01_LL.world` | `2,133,102` B | `153` | `refpack=140, uncomp=13` |
| `GD_GardenEstate_02.world` | `3,002,211` B | `145` | `refpack=131, uncomp=14` |
| `GD_GardenPark_01.world` | `2,518,425` B | `130` | `refpack=118, uncomp=12` |
| `GD_GardenSuburbs_01_LL.world` | `2,450,968` B | `153` | `refpack=144, uncomp=9` |
| `GD_GardenWard_01_LL.world` | `2,892,355` B | `155` | `refpack=142, uncomp=13` |
| `GD_RBH_glade_01.world` | `923,634` B | `126` | `refpack=114, uncomp=12` |
| `GD_wardVenue_01.world` | `5,316,464` B | `442` | `refpack=431, uncomp=11` |
| `SO_CactusBeach_01.world` | `6,233,993` B | `449` | `refpack=437, uncomp=12` |
| `SO_CactusVenus_01.world` | `4,900,844` B | `439` | `refpack=426, uncomp=13` |
| `SO_DesertPark_01.world` | `2,309,394` B | `404` | `refpack=392, uncomp=12` |
| `SO_RBH_Cave_01.world` | `615,605` B | `74` | `refpack=59, uncomp=15` |
| `SO_SkywardPalms_01.world` | `3,032,393` B | `146` | `refpack=134, uncomp=12` |
| `SO_celebrityEstates_01.world` | `5,325,023` B | `432` | `refpack=419, uncomp=13` |
| `SO_retroSuburbs_01.world` | `3,929,694` B | `444` | `refpack=431, uncomp=13` |

### Top Resource Type IDs Across All 18 `.world` Files
- `0x00b2d882` (`DDS` textures): `2,685`
- `0xae39399f` (terrain / layer geometry): `682`
- `0x033b2b66` (world / routing / mesh data): `341`
- `0x91568fd8`: `167`
- `0x12952634` (`.dat`): `167`
- `0xaee860e4`: `24`
- Per-world singletons (`18` each — 1 per `.world` file): `0xe0ed7129`, `0xbc80ed59`, `0x19301120`, `0x9063660e`

### Smallest Area Deep Dive: `CAS_GCW.world` (`408,298` B, `61` entries)
- `0x00b2d882` (`DDS`): `28` entries (`47,866` B)
- `0xae39399f`: `8` entries (`187,372` B — largest share by byte size)
- `0x033b2b66`: `4` entries (`139,512` B)
- Per-world metadata/spatial singletons (`1` each): `0x19301120` (`492` B), `0xbc80ed59` (`32` B), `0x71a449c9` (`50` B), `0x20d81496` (`20` B), `0xfcb1a1e4` (`8` B), `0x892c4b8a` (`16` B), `0x3bf8fd86` (`8` B), `0xc0084996` (`20` B), `0x0a227bcf` (`20` B)

---

## 4. Takeaways for OpenTS4-RS
- **One `DATA` crate covers both shaders and `SIMDATA`:** Implement `DATA` v`0x0100` + `0x0101` with self-relative `i32` pointers and the full field type table (`0x00..0x15`).
- **Both `zlib` (`0x5A42`) and EA RefPack/QFS (`0xFFFF`) are mandatory:** `Simulation*.package` uses `zlib`, while `STBL` (`Strings_ENG_US.package`) and all `18` `.world` area packages use RefPack (`0xFFFF`).
- **`STBL` v5 is tiny and exact:** 21-byte header + `(u32 key, u8 flags, u16 len, utf8)` records (`58,467` English strings in `4.3 MB` uncompressed).
