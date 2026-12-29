# Hidden Gems, Undocumented Formats & Archaeology Sweep (Patch `1.130.87`)

Read-only archaeology sweep across **`67`** DBPF archives (diffed against `139` known `0xXXXXXXXX` hex literals in `research/*.md`), loose install files across macOS and Windows Steam, `LDNB` v3 save blobs, and `Gameplay/*.zip` dormant/Olympus modules. Ranked **highest value for `OpenTS4-RS` first**.

**Tool:** [inspect_hidden_gems.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_hidden_gems.py) (strictly read-only)

---

## 1. #1 Find — `JAZZ` (`0x02D5DF13`, `4,165` Entries) Is a `DATA` v`0x0101` Container!
- **`SimulationDeltaBuild0.package` / `ClientDeltaBuild0.package`:** `1,063` entries each (`4,165` across all scanned archives), `100%` `zlib`.
- **Header:** `b"DATA\x01\x01\x00\x00"` (`7` tables, `3` schemas, e.g., `Toddler_View` with `Actor`, `Parameter`, `enum`, `labels` `baby..elder`, `sitTemplate`, `master`/`virtual`).
- **Why this is huge:** EA's universal **`DATA` v`0x0100`/`0x0101`** format now powers **4 major subsystems** — `.precomp` shaders, `SIMDATA`, `COMBINED_TUNING`, **and `JAZZ` Animation State Machines**. Our existing `opents4-core::data` parser reads `JAZZ` natively with zero new container code!

---

## 2. #2 Find — `LDNB` v3 Lot Architecture Blobs (Header Cracked)
Embedded in `ZoneObjectData.architecture_data` (saves) and `LotTemplate.architecture` (`.blueprint` lots):

| Offset | Type | Field | Streamlet Single | Havisham House | Rusty Horseshoe |
|---:|---|---|---:|---:|---:|
| `+0x00` | `char[4]` | `magic` | `"LDNB"` | `"LDNB"` | `"LDNB"` |
| `+0x04` | `u32` | `version` | `3` | `3` | `3` |
| `+0x08` | `u64` | `reserved` | `0` | `0` | `0` |
| `+0x10` | `u32` | `section_count` | `34` | `33` | `33` |
| `+0x14` | `u32` | `section_table_offset` | `104,056` | `117,752` | `212,416` |
| `+0x18` | `u32` | `footer_offset` | `104,748` | `118,424` | `213,088` |
| `+0x1c` | `u32` | `header_size` | `40` (`0x28`) | `40` | `40` |
| `+0x20` | `u32` | `table_b_count` | `34` | `33` | `33` |
| `+0x24` | `u32` | `table_b_offset` | `104,328` | `118,016` | `212,680` |
| *(total)* | — | *blob bytes* | `104,853` B | `118,526` B | `213,190` B |

*(All 3 lots share the `0x9f5cff10` signature word immediately after the section count header.)*

---

## 3. #3 Find — High-Value Undocumented DBPF Type IDs (`121` Total Found)

| Priority | Type ID | Count | Compression | Size (min/p50/max) | Format / Magic | Role |
|---|---|---:|---|---|---|---|
| **High** | **`0x03B4C61D`** | **`13,134`** | `100% zlib` | `60 / 60 / 444` B | RCOL v3 **`"LITE"`** | Object light rig definitions |
| **High** | **`0xBDD82221`** | **`3,226`** | `3,178 zlib` + `48 raw` | `118 / 194 / 511` B | **`"AUEV"` v2** | Audio Event names (`ButtonPress.Interactions.Button...`) |
| **High** | **`0xBA856C78`** | **`1,723`** | `100% zlib` | `306 / 104,386 / 704,944` B | **`"DXT5RLES"`** | Specular companion format to `DXT5RLE2` (`RLE2`) |
| **Med** | **`0x6F40796A`** | **`2,460`** | `100% zlib` | `96 / 1,248 / 16,900` B | **`"WRPR"` v2** | Bounds/proxy floats (`143.98, 154.47, 162.00...`) |
| **Med** | **`0x1B192049`** | **`12,430`** | `100% zlib` | `493 / 1,691 / 118,275` B | Custom LE (`Delta0` only) | Post-launch binary metadata |
| **Med** | **`0xAC16FBEC`** | **`3,634`** | `100% zlib` | `81 / 283 / 822` B | RCOL v3 | Undocumented RCOL resource |
| **Med** | **`0x9D1AB874`** | **`2,254`** | `100% zlib` | `165 / 181 / 197` B | RCOL v3 (`ext=1`) | Linked RCOL descriptor |
| **Med** | **`0x16CA6BC4`** | **`1,043`** | `100% zlib` | `80 / 80 / 80` B | RCOL v3 (fixed 80 B) | Fixed-size RCOL descriptor |
| **Low** | `0x3C2A8647` | `112,431` | `100% raw` | `1,967 / 3,520 / 13,756` B | `JFIF` JPEG | `thumbnails*.package` cache |
| **Low** | `0x3C1AF1F2` | `80,324` | `100% raw` | `3,874 / 5,584 / 7,673` B | `JFIF` JPEG | `thumbnails*.package` cache |
| **Low** | `0x5B282D45` | `1,288` | `100% raw` | `2,495 / 3,725 / 8,609` B | `JFIF` JPEG | `thumbnails*.package` cache |

*(Other notable custom `zlib` clusters: `0xD5F0F921` `8,321`, `0x025ED6F4` `3,832`, `0xEAA32ADD` `2,992`, `0x71BDB8A2` `2,538`, `0xB4F762C9` `2,363`, `0x0418FE2A` `1,432`, `0x8B18FF6E` `1,214`, `0x74050B1F` `1,045`.)*

---

## 4. #4 Find — Live Project Olympus & Debug Infrastructure in Shipping `1.130.87`
Scanned across `base.zip`, `core.zip`, and `simulation.zip`:
- **`gsi` (`91` modules!):** Full internal **Gameplay Simulation Inspector** still ships in `core.zip`, including `sims4/gsi/http_service.pyc`, `archive.pyc`, `command_buffer.pyc`, `dispatcher.pyc`, and `schema.pyc`. *(Immense reference value for inspecting live engine state!)*
- **`telemetry` (`18` modules)**, **`retail` (`14` modules)**, **`cheat` (`8` modules)**, **`profanity` (`2`)**, **`mtx` (`2`)**, **`assert` (`2`)**.
- **No static `olympus`, `cohab`, `invitation`, `multiplayer`, or `serverclock` `.pyc` filenames** remain — multiplayer remnants survive only inside native `Simulation_x64.dll` exports (`_areaops`: `send_cohab_invitation`, `send_relationship_handshake`, `accept_invitation`, `reject_invitation`, `cancel_invitation`, `query_invitations`; `_mdz`: `get_zone_by_session_id`; `_social_module`: `post_wall`).

---

## 5. #5 Find — Platform-Unique Loose Files (macOS vs. Windows Steam)
- **Windows Steam `Game/Bin/` only:**
  - `CChromaEditorLibrary.dll` (`296,304` B) & `CChromaEditorLibrary64.dll` (`364,912` B) — **Razer Chroma RGB LED** integration!
  - `TS4_DX9_x64.exe` (`43,938,672` B), `TS4_Launcher_x64.exe` (`1,075,056` B), `TS4_x64.exe` (`45,191,536` B), `Simulation_x64.dll` (`17,424,240` B), `python37_x64.dll` (`3,703,664` B)
- **macOS `Contents/` only:**
  - `res/Shaders_Metal.precomp` (`83,008,257` B), `res/Metal.metallib` (`1,384,777` B), `res/profcomp.dat` (`940,332` B)
  - `MacOS/The Sims 4` (`90,646,784` B universal), `Frameworks/Simulation.dylib` (`33,901,072` B universal), `Frameworks/libpython370.dylib` (`8,097,888` B universal), `Resources/Assets.car` (`678,472` B)
- **Non-package file counts (macOS):** `.cfg` (`243`), `.ini` (`125`), `.txt` (`19`), `.html` (`18`), `.dylib` (`13`), `.dat` (`4`), `.sgr` (`3`), `.metallib` (`1`), `.precomp` (`1`), `.xml` (`1`).
