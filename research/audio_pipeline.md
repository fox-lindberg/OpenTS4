# The Sims 4 Audio Pipeline: Resources, Codecs & Trigger Boundary (Patch `1.130.87`)

Read-only map of The Sims 4's audio resource types across all 18 `Data/Client/*Build*.package` archives, EA audio stream headers, and the Python↔client audio trigger boundary.

**Tool:** [inspect_audio.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_audio.py) (strictly read-only)

---

## 1. Audio Resource Inventory (`Data/Client/*Build*.package`)

Audio is the **#1 and #2 largest resource category by count and total size** in the entire base game (**8.43 GB** across the 18 `ClientFullBuild*` + `ClientDeltaBuild*` archives). Every single audio resource is stored **uncompressed (`0x0000`)** inside DBPF 2.1 because the EA codecs are already compressed.

| Type ID | Name / Format | Active Count | Total Stored Size | DBPF Compression | Archives |
|---|---|---:|---:|---|---|
| **`0x01A527DB`** | **`SNR` / EA Audio Sample** (EALayer3 v2 / XAS) | **`274,563`** | **`7,091,884,227` B (~6.60 GiB)** | `100% uncompressed` | `ClientDeltaBuild1–5`, `ClientFullBuild1–5` (+ `41` localized clips in `Strings_ENG_US.package`) |
| **`0xFD04E3BE`** | **`AUDT` / `PROPS`** (Audio Event / Property Metadata) | **`104,246`** | **`12,777,653` B (~12.2 MiB)** | `100% uncompressed` | `ClientDeltaBuild1` (`68,001`), `ClientFullBuild1` (`36,245`) |
| **`0x01EEF63A`** | **`SNS`** (Streamed Audio / Music Stations) | **`203`** | **`1,322,840,512` B (~1.23 GiB)** | `100% uncompressed` | `ClientDeltaBuild1–5`, `ClientFullBuild1–5` (~6.5 MiB avg/track) |

*(Correction to earlier note: the `41` `0x01A527DB` entries in `Strings_ENG_US.package` are localized audio clips, not Scaleform SWF/GFX. Scaleform movies are **`0x62ECC59A`** inside `UI.package`.)*

---

## 2. Codec & Header Structure

### A. `0x01A527DB` — EA `SNR` (EALayer3 v2)
Sample (`ClientDeltaBuild1.package`, `I=0x8c5d40aaaff60c14`, `31,320` B):
```
05 00 7d 00  00 01 6e 5a  00 00 7a 50  00 01 6e 5a ...
```
- `+0x00` (`u8`): `0x05` — EA **`SNR`** codec ID (**EALayer3 v2 (P)**)
- `+0x01` (`u8`): `0x00` — channel/loop flags (`0x00` = mono)
- `+0x02` (`u16` **big-endian**): `0x7d00` = **`32,000 Hz`** sample rate
- `+0x04` (`u32` **big-endian**, top 2 bits flags / 24-bit count): `0x00016e5a` = **`93,786` samples** (~`2.93s` at 32 kHz)
- `+0x08` (`u32` **big-endian**): `0x00007a50` = **`31,312` B** first EALayer3 frame block (`31,312 + 8 = 31,320` B — exact match to entry size!)

### B. `0x01EEF63A` — EA `SNS` (Streamed Music)
Sample (`ClientDeltaBuild1.package`, `I=0x82fb2d2fb7dd306f`, `5,331,456` B):
- Big-endian framed stream: first word is chunk size (`0x00000318` = `792` B header chunk / `0x000001d2` = `466` B), followed by streamed EALayer3/EA audio blocks.

### C. `0xFD04E3BE` — `AUDT` / `PROPS` (Sound Event & Mixer Properties)
Sample (`ClientDeltaBuild1.package`, `I=0x1ee1346fc80141b9`, `98` B):
- Compact `0x03 0x00` property descriptor mapping event hashes to sample TGIs, gain, attenuation, pitch, and mixer bus routing.

---

## 3. Simulation ↔ Client Audio Boundary

There is **no** `_audio` or `_sound` native Python module in `Simulation_x64.dll` — all audio playback runs on the **client side** (`CoreAudio` / `AudioUnit` / `AudioToolbox` on macOS) and is triggered exclusively through **protobuf `DistributorOps` over `_omega.send`**.

### `Audio_pb2` Messages (4)
| Message | Fields |
|---|---|
| `SoundStart` | `1: object_id (u64)`, `2: channel (u32)`, `3: sound_id (u64)`, `4: is_vox (bool)`, `5: joint_name_hash (u32)`, `6: play_on_active_sim_only (bool)`, `7: sound_name (string)` |
| `SoundStop` | `1: object_id (u64)`, `2: channel (u32)` |
| `SoundSkipToNext` | `1: object_id (u64)`, `2: channel (u32)` |
| `SoundResource` | `1: sound (msg)`, `2: music_track_snippet (msg)` |

### `DistributorOps_pb2.Operation.Type` Audio / Voice Ops
- `SOUND_START = 36` / `SOUND_STOP = 18`
- `SET_AUDIO_EFFECTS = 29`
- `SET_VOICE_PITCH = 30` / `SET_VOICE_ACTOR = 48` / `SET_VOICE_EFFECT = 181` / `SET_VOICE_SUFFIX_OVERRIDES = 1200`
- `OBJECT_AUDIO_PLAYLIST_SKIP_TO_NEXT = 144`
- `SET_SIM_GAMEPLAY_FILTER_FX = 33`

### Python Layer (`simulation.zip`, 10 modules)
- `audio/primitive.py`: `PlaySound`, `play_tunable_audio`, `TunablePlayAudio`, `TunablePlayAudioAllPacks` — builds `Audio_pb2.SoundStart` and sends via `GenericProtocolBufferOp`.
- `audio/voice/voice_pitch.py`: `VoicePitchModifier` — drives `SET_VOICE_PITCH` for Simlish pitch variation.
- Other modules: `audio/audio_constants.py`, `audio/audio_effect_data.py`, `audio/object_voice_actor_state.py`, `audio/tunable_audio.py`, `interactions/utils/audio.py`, `objects/components/stored_audio_component.py`.

---

## 4. Deep Verification (`AUDT`/`PROPS`, `SNR`, `SNS` — Patch `1.130.87`)

**Tool:** [inspect_audio_deep.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_audio_deep.py) (strictly read-only; verified against SHA-256 identical macOS `ClientDeltaBuild1–5.package` / `ClientFullBuild1–5.package`, indexing `272,511` active `SNR` + `203` unique `SNS` TGIs).

### 4.1 `0xFD04E3BE` (`AUDT` / `PROPS`) Version Split & Binary Layout
| Archive | Active Count | Sampled (`2,000`) Versions | Size (min / p50 / max) |
|---|---:|---|---|
| `ClientFullBuild1.package` | `36,245` | **`v1`: `2,000` (`100%`)** | `66 / 98 / 594` B |
| `ClientDeltaBuild1.package` | `68,001` | **`v3`: `1,980` (`99.0%`)**, **`v4`: `18`**, **`v6`: `2`** | `74 / 119 / 1,103` B *(max in archive: `10,405` B)* |

#### Header & Sample-Ref Layout (little-endian)
- `+0x00` (`u16`): `version` (`1` base, `3`/`4`/`6` delta)
- `+0x02` (`u64`): parent / sound-bank key hash (e.g., `0x7709a9ab0ac99824`)
- `+0x0a` (`u32`): `sample_count` (e.g., `3` variants, up to `545` / `0x0221` in largest `AUDT` `I=0xf9952989dbbfb97b`)
- `+0x0e` (`u64[sample_count]`): **direct little-endian `0x01A527DB` (`SNR`) `instance_id` references**
- Trailing section: fixed attenuation/gain/priority block (note `0x7f80` sentinel) + `(u32 count, u32 prop_hash, ...)` property tags (e.g., `0xc67428e6` shared across all 5 sampled entries)

#### Verified `AUDT` → `SNR` Cross-References (`5 / 5`, `15 / 15` Target TGIs Found)
| `AUDT` `instance_id` | Ver | Size | Referenced `0x01A527DB` (`SNR`) `instance_id`s (all verified) |
|---|---:|---:|---|
| `0x556ee7d6e88d8c50` | `v3` | `108` B | `0xe0dc3bbbdab626ba`, `0xe0dc3bbbdab626b9`, `0xe0dc3bbbdab626b8` |
| `0x556ee7d6e88d8c53` | `v3` | `108` B | `0xe0e6c4bbdabf63e8`, `0xe0e6c4bbdabf63ee`, `0xe0e6c3bbdabf621b` |
| `0xe92364b26c4ee1d4` | `v3` | `108` B | `0x95d0783b0e88d724`, `0x95d0773b0e88d556`, `0x95d0783b0e88d726` |
| `0xe92364b26c4ee1d5` | `v3` | `108` B | `0x95d3fd3b0e8beed5`, `0x95d3fc3b0e8bed08`, `0x95d3fc3b0e8bed02` |
| `0xe92364b26c4ee1d7` | `v3` | `108` B | `0x95dae93b0e91ebac`, `0x95dae93b0e91ebaa`, `0x95dae83b0e91e9d5` |

### 4.2 `0x01A527DB` (`SNR`) Codec & Frame-Walk Distribution (`997` Sampled Across `ClientDeltaBuild1–5`)
| Field | Value | Count | Share |
|---|---|---:|---:|
| **Codec ID (`+0x00`)** | **`0x05` (EALayer3 v2)** | **`997`** | **`100.0%`** |
| **Channel/loop byte (`+0x01`)** | `0x00` (mono) | `982` | `98.5%` |
| | `0x04` (stereo) | `15` | `1.5%` |
| **Sample rate (`+0x02` `u16` BE)** | `32,000 Hz` | `525` | `52.7%` |
| | `44,100 Hz` | `471` | `47.2%` |
| | `48,000 Hz` | `1` | `0.1%` |
| **BE block frame-walk to EOF** | **Clean EOF** | **`991`** | **`99.4%`** |
| | Non-EOF (`ctrl` / looped) | `6` | `0.6%` |

*(No secondary codec IDs appeared anywhere in the 997-entry stride sample — `0x05` EALayer3 v2 dominates base-game SFX/voice.)*

### 4.3 `0x01EEF63A` (`SNS`) Distribution (`203` Unique, `50` Deep-Sampled)
- **Size (min / p50 / max):** `814,528` / `3,494,912` / `30,399,936` B
- **Leading BE `u32` chunk sizes:** `0xef` (×7), `0x112` (×6), `0x317` (×2), `0x2ef` (×2), `0x135` (×2), `0x1e4` (×2)
- **Byte `+0x08`:** `0x00` across all `50 / 50` sampled tracks.

### 4.4 External Decoder Check (`ffmpeg`)
- `/opt/homebrew/bin/ffmpeg` returned `rc=183` (`Invalid data found when processing input`) on raw `SNR` (`I=0x8c5d40aaaff60c14`) and `SNS` (`I=0x9bab3de7cff0cc42`) blobs; neither `vgmstream-cli` nor `ealayer3` is installed locally.
- **Implication:** `OpenTS4-RS` will need either a native Rust EALayer3 v2 (`0x05`) decoder or an explicit EA `SNR`/`SNS` framing wrapper rather than delegating raw blobs to stock `ffmpeg`.

---

## 5. OpenTS4-RS Takeaways
- **Audio codec priority:** An **EALayer3 v2 (`0x05`)** decoder handles the bulk of the `274,563` `0x01A527DB` SFX/voice clips and streamed `0x01EEF63A` music tracks (no DBPF decompression needed — all `0x0000` uncompressed).
- **Minimal wire integration:** Only `SoundStart`, `SoundStop`, `SoundSkipToNext`, and the voice actor/pitch ops need to be handled on the client side of `_omega.send`.
- **Big-endian audio headers:** Unlike DBPF/`DATA`/`STBL`/`RIG` (all little-endian), EA `SNR`/`SNS` headers are **big-endian**!
