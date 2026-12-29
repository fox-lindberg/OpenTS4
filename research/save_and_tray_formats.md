# The Sims 4 Save & Tray Formats (Patch `1.130.87`)

Read-only inspection of a live patch `1.130.87` `.save` archive and `Tray/` exports. Zero game files or user saves were modified.

**Sources inspected (read-only):**
- `~/Documents/Electronic Arts/The Sims 4/saves/Slot_00001112.save` (`10,126,608` B)
- `~/Documents/Electronic Arts/The Sims 4/Tray/` (`112` files: `42` `.hhi`, `28` `.sgi`, `21` `.trayitem`, `21` `.householdbinary`)

---

## 1. `.save` DBPF 2.1 Archive (`Slot_00001112.save`)

- **Container:** Standard **DBPF 2.1** (`major=2, minor=1`), `381` entries, `index_offset = 0x9a5b5c` (EOF), `index_size = 10,676` B.
- **Compression:** **`380` `internal_refpack` (`0xFFFF` / EA QFS)** + **`1` `uncompressed` (`0x0000`)** — zero `zlib` entries. *(Confirms our `opents4-core::refpack` decoder is required for saves as well as `STBL` and `.world` files.)*

### Resource Type ID Breakdown
| Type ID | Count | Role |
|---|---:|---|
| **`0x00000006`** | **`377`** | Per-zone / lot object persistence chunks (`FileSerialization` / `SaveGameData` sub-blobs) |
| **`0x0000000D`** | **`1`** | Primary **`SaveGameData`** (`GameplaySaveData_pb2` / `FileSerialization_pb2`) protobuf blob |
| `0x0000000F` | `1` | Save singleton metadata chunk |
| `0x00000010` | `1` | Save singleton metadata chunk |
| `0x00000014` | `1` | Save singleton metadata chunk |

- **Sample `0x0000000D` (`I=0x000000006d620033`):** `874,548` B RefPack-compressed (`50 fb 35 bd 8d` → **`3,521,933` B** uncompressed protobuf payload).

---

## 2. `Tray/` File Formats (`112` Files)

All `Tray/` files use simple little-endian `u32` header prefixes wrapping protobuf or image payloads (no DBPF wrapper). No `.blueprint`/`.bpi` files were present in this user's `Tray/`.

| Extension | Count | Sample File | File Size | Header Layout | Payload |
|---|---:|---|---:|---|---|
| **`.trayitem`** | `21` | `0x00000001!0x002f1794a7fb05db.trayitem` | `16,334` B | `u32 version (0)`, `u32 payload_len (16,326)` → `16,326 + 8 = 16,334` B exact | `Exchange_pb2.TrayMetadata` protobuf (`08 db 8b ec bf ca f2 c5 17...`) |
| **`.householdbinary`** | `21` | `0x00000000!0x002f1794a7fb05db.householdbinary` | `221,314` B | `u32 version (2)`, `u32 block_len (129,208)`, `u32 flags (0)`, `u32 proto_len` | Household / Sim `SimObjectAttributes` / `GameplaySaveData` protobuf (`0a 91 f1 07...`) |
| **`.sgi`** | `28` | `0x00000013!0x002f1794a7fb05dc.sgi` | `52,745` B | `u32 payload_len (52,721)`, `u32 flags (0)` (`+24` B header) | Sim portrait image (`8e fc 24 48...`) |
| **`.hhi`** | `42` | `0x06562e02!0x002f1795f38c4ce2.hhi` | `17,319` B | `u32 payload_len (17,295)`, `u32 flags (0)` (`+24` B header) | Household portrait image (`8e fc 24 48...`) |

---

## 3. Deep Payload Inspection (`Slot_00001112.save` — `10,151,319` B, `400` Entries)

**Tool:** [inspect_save_payloads.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_save_payloads.py) (strictly read-only; reuses `inspect_dbpf.py`, `inspect_simdata.py` RefPack decoder, and `inspect_wire_boundary.py` protobuf descriptor stub against macOS `generated.zip` `57 / 57` `*_pb2.pyc` schemas).

> **Note:** Between the earlier snapshot (`10,126,608` B, `381` entries) and this re-save (`10,151,319` B, `400` entries), `SaveGameData.zones` / `0x00000006` grew from `377` to **`396`** entries, and `0x0000000F` + `0x00000014` are stored uncompressed alongside RefPack-compressed `0x00000010` (`398` RefPack + `2` uncompressed).

### 3.1 `0x0000000D` — `FileSerialization_pb2.SaveGameData`
- **Instance:** `0x000000006d620033` (`guid=1835139123`), `group=0x00000000`
- **Size:** `884,058` B RefPack (`0xFFFF`) → **`3,596,719` B** decompressed protobuf

| Field # | Field Name | Type | Count | Wire Bytes | Notes |
|---:|---|---|---:|---:|---|
| `1` | `guid` | `uint32` | `1` | `6` | `1835139123` (`0x6d620033`) |
| `2` | `save_slot` | `SaveSlotData` | `1` | `228,428` | `gameplay_data` (`228,207` B), `compatibility_version=13000`, `active_household_id=314152133410816057`, `slot_name='My Saved Game 4,369'` |
| `3` | `account` | `AccountData` | `1` | `638` | `client_version='1.130.87.1220'`, `gameplay_account_data` (`436` B), `number_of_saves=9`, `number_of_saves_script_mods=9` |
| `4` | `neighborhoods` | `repeated NeighborhoodData` | `38` | `44,211` | |
| `5` | `households` | `repeated HouseholdData` | `161` | `105,771` | |
| `6` | `sims` | `repeated SimData` | `342` | `2,742,093` | **Largest section (`76.2%` of `SaveGameData`)** |
| `7` | `zones` | `repeated ZoneData` | `396` | `126,594` | `1:1` match with `0x00000006` chunks |
| `8` | `streets` | `OpenStreetsData` | `1` | `21,814` | `objects` (`19,759` B), `10` `situation_seeds`, `sim_time_on_save=874412` |
| `11` | `object_fallbacks` | `ObjectFallbackDataList` | `1` | `326,958` | **`33,231` `ObjectFallbackData` entries** |
| `14` | `gameplay_data` | `GameplayData` | `1` | `4` | `daily_sim_info_creation_count=1` |
| `23` | `protected_households_story_progression_rule_set` | `StoryProgressionRuleSet` | `1` | `101` | `12` rules, `enabled=0` |
| `24` | `unprotected_households_story_progression_rule_set` | `StoryProgressionRuleSet` | `1` | `101` | `12` rules, `enabled=1` |

### 3.2 `0x00000006` — `FileSerialization_pb2.ZoneObjectData` (`396` Chunks)
- **`instance_id` mapping:** **`396 / 396` (`100%`)** exact match to `SaveGameData.zones[].zone_id`.
- Active zone **`0x045c17b36dd10cba`** (*Streamlet Single*) is present (`13,473` B RefPack → `123,531` B decompressed).
- **Wrapper schema (`FileSerialization_pb2.ZoneObjectData`):**
  - `[1] zone_id` (`fixed64`) — matches DBPF `instance_id`
  - `[2] architecture_data` (`bytes`) — raw **`LDNB` v3** binary blob (`b"LDNB\x03\x00\x00\x00"`, Lot Data Node Binary)
  - `[3] objects` (`msg:ObjectList`) — repeated `ObjectData` (`39` fields: `object_id`, `owner_id`, `parent_id`, `slot_id`, `position`, `loc_type`, `guid`, `attributes`, etc.)
  - `[4] active_data_index` (`int32`, `0` in sampled lots)
  - *(Optional fields `5` `sub_venue_keys` and `6` `is_modified_from_lot_template` were unset on sampled entries.)*

| Sample | `instance_id` (`zone_id`) | Zone Name | Comp B | Decomp B | `LDNB` B | `objects` B | `ObjectData` Count |
|---|---|---|---:|---:|---:|---:|---:|
| Active | `0x045c17b36dd10cba` | Streamlet Single | `13,473` | `123,531` | `104,853` | `18,659` | **`78`** |
| Smallest | `0x045c17b36dd34e18` | *(empty lot)* | `9` | `9` | — | — | `0` |
| Mid | `0x045c17b36dd34842` | Havisham House | `7,679` | `124,333` | `118,530` | `5,792` | — |
| Large | `0x045c17b36ddcf9be` | The Rusty Horseshoe | `24,683` | `235,491` | `213,194` | `22,286` | — |
| Max | `0x045c17b36dd33f2a` | Von-Windenburg Estate | `164,843` | `2,645,673` | `2,607,851` | `37,811` | — |

### 3.3 Singletons `0x0000000F`, `0x00000010`, `0x00000014` — JFIF/`ALFA` Thumbnails (Not Protobufs)
All three singleton chunks are **JPEG images with an embedded `APP0 ALFA` alpha-channel segment** (`ff d8 ff e0 00 10 4a 46 49 46 ... 41 4c 46 41`):

| Type ID | `instance_id` | Codec | Comp B | Decomp B | Dimensions | `ALFA` |
|---|---|---|---:|---:|---|---|
| **`0x0000000F`** | `0x045c17b36dd10cba` *(active zone)* | `0x0000` (raw) | `16,907` | `16,907` | **`256×256`** | Yes |
| **`0x00000010`** | `0x045c17b36dd10cba` *(active zone)* | `0xFFFF` (RefPack) | `9,679` | `12,389` | **`400×400`** | Yes |
| **`0x00000014`** | `0x0000000000000000` | `0x0000` (raw) | `6,078` | `6,078` | **`180×120`** | Yes |

---

## 4. `Tray/` `.blueprint` / `.bpi` Check & `LotTemplate_pb2` Schema

- Current `Tray/` contents (`117` files): `44` `.hhi`, `29` `.sgi`, `22` `.trayitem`, `22` `.householdbinary` — **zero `.blueprint` or `.bpi` files present**.
- Schema from `generated.zip` (`protocolbuffers/LotTemplate_pb2.pyc`) ready for exported lots:
  - **`LotTemplate`** (`2` fields): `[1] lot_object_list` (`msg:LotObjectList`), `[2] architecture` (`bytes` — `LDNB` binary)
  - **`LotObjectList`** (`2` fields): `[1] lot_id` (`uint32`), `[2] lot_objects` (`repeated msg:LotObject`)
  - **`LotObject`** (`23` fields): `[1] id`, `[3] quat_pos` (`Transform`), `[4] object_def_guid`, `[5] level`, `[6] parent_id`, `[7] slot_hash`, `[8] slot_index`, `[9] object_state_idx`, `[10] parent_type`, `[11] parent_location`, `[12] light_color`, `[13] scale`, `[14] light_dimmer_value`, `[15] object_def_guid64`, `[16] geo_state_id`, `[17] model_override_key`, `[18] material_state_id`, `[19] buildbuy_use_flags`, `[20] texture_id`, `[21] attributes` (`bytes`), `[22] material_variant`, `[23] texture_effect`, `[24] multicolor`

---

## 5. OpenTS4-RS Takeaways
- Our existing `opents4-core::dbpf` + `opents4-core::refpack` already reads `.save` archives natively without any new codecs.
- `.trayitem` and `.householdbinary` only need 8–16 byte `u32` prefix stripping before feeding directly into `Exchange_pb2` / `GameplaySaveData_pb2` protobuf decoders.
- Save-file singletons `0x0F`/`0x10`/`0x14` can be passed straight to a JPEG decoder (with optional `APP0 ALFA` extraction) — no protobuf handling needed.
- `ZoneObjectData.architecture_data` and `LotTemplate.architecture` both embed **`LDNB` v3** binary architecture blobs.
