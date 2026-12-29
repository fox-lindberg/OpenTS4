# Animation Pipeline: `JAZZ` (`ASM`), `CLIP` & `ARB` (Patch `1.130.87`)

Read-only inspection of The Sims 4's end-to-end animation pipeline across `SimulationFullBuild0.package`, `SimulationDeltaBuild0.package`, `ClientDeltaBuild0.package`, `generated.zip`, and our live macOS wire captures.

**Tool:** [inspect_animation.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_animation.py) (strictly read-only)
**Companion docs:** [anim_rig_ftpt_formats.md](file:///Users/kyle/OpenTS4-RS/research/anim_rig_ftpt_formats.md) (`RIG 3.1`, `_pilC3S_` v2) · [ghidra_simulation_deep_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/ghidra_simulation_deep_1_130_87.md) (`318` `Sims3::Animation::*` RTTI)

---

## 1. Census & Base-to-Delta Migration

| Resource | Type ID | `FullBuild0` | `DeltaBuild0` | Format / Version | Size (min / p50 / max) | Verified |
|---|---|---:|---:|---|---|---|
| **`JAZZ` (`ASM`)** | `0x02D5DF13` | `488` | **`1,063`** | **`<?xml`** (base) → **`DATA v0x0101`** (delta) | `1,842 / 6,386 / 249,858` B *(delta)* | **`1,063 / 1,063`** `0x0101` |
| **`CLIP`** | `0x6B20C4F3` | `9,917` | **`21,646`** | Outer **`v18`** + `_pilC3S_` **`v2`** | `425 / 75,166 / 379,475` B | **`300 / 300` (`100%`)** |
| **`ClipHeader`** | `0xBC4A5044` | `9,917` | **`21,646`** | `v14` / `v16` / `v18` | — | `1:1` with `CLIP` |

> **Identical migration pattern to `COMBINED_TUNING`:** Base `FullBuild0` stores all `488` `JAZZ` ASMs as plain **`<?xml`** (`3c3f786d`, up to **`15.7 MB`**!), while `DeltaBuild0` packs all **`1,063`** into **`DATA v0x0101` `PackedXmlDocument`** (always **`7` tables / `3` schemas**, max **`249 KB`** — **63× smaller!**). Our existing `opents4-core::data` + `opents4-core::tuning` reader parses them natively!

---

## 2. `JAZZ` (`0x02D5DF13`) `DATA v0x0101` State Machine Structure

Every sampled delta `JAZZ` entry (`200 / 200`) shares the exact same `DATA v0x0101` container (`7` tables, `3` schemas — `PackedXmlDocument`, `PackedXmlNode`, `PackedXmlAttribute`):
- Root `<ASM name="..." dcc="sage">` *(authored by EA's internal Sims Animation Graph Editor)*
- `<Actor name="..." type="Sim|Object" master="true|false" virtual="true|false" />`
- `<Parameter name="..." type="enum|bool|string" labels="..." default="..." />`
- `<State name="...">` / transitions / decision graph / clip references & event hooks

### Verified Samples (`SimulationDeltaBuild0.package`)
| `instance_id` | ASM Name | Size | Tables / Schemas | Sample Actors |
|---|---|---:|---|---|
| `0xd3a14c7cf5f31485` | `Toddler_View` | `11,426` B | `7 / 3` | `Sim` (master), `sitTemplate` (`Object`) |
| `0xcded81ad402ff53e` | `Bed_TuckIn_Interaction` | `5,442` B | `7 / 3` | `Sim` (master), `bedIKRef` (`Object`) |
| `0x96b3870709e21b76` | `LunarCycle_Moonbathe_OnTowel` | `4,946` B | `7 / 3` | `Sim` (master), `towel` (`Object`) |
| `0xa94d474b7a3be3ab` | `animalMini_sheep_soc_T_shear` | `6,546` B | `7 / 3` | `Sim` (master), `animalObject` (`Object`) |

---

## 3. `CLIP` (`0x6B20C4F3`) Verified Stats (`300 / 300` Sampled)
- **Outer version:** **`v18`** (`300 / 300`, `100%` `zlib`)
- **Embedded `_pilC3S_` payload:** **`v2`** (`300 / 300`, `100%` located)
- **Tick length:** **`0.03333 s` (`30 FPS`)** (`300 / 300`)
- **Bone channel count:** `min = 4` (simple objects), `p50 = 160` (full Sim), `max = 280`
- **Bone references:** lowercase FNV-1 32-bit hashes matching `RIG 3.1` verbatim
- **Native event types (`Sims3::Animation::*`):** `SoundEvent`, `EffectEvent`, `ParentEvent`, `CensorEvent`, `ScriptEvent`

---

## 4. `ARB` (`op_type: 34`) Wire Boundary & Live Stats

### `Animation_pb2` Protobuf Schemas (`generated.zip`)
- **`AnimationRequestBlock` (`5` fields):**
  - `[1] arb_data` (`required bytes` — serialized native `Sims3::Animation::AnimationRequestBlock` stream)
  - `[2] event_handlers` (`repeated msg:AnimationEventHandler`)
  - `[3] objects_to_reset` (`repeated msg:ManagerObjectId`)
  - `[4] is_interruptible` (`optional bool`)
  - `[5] should_analyze` (`optional bool`)
- **`AnimationEventHandler` (`3` fields):** `[1] event_type (u32)`, `[2] event_id (u32)`, `[3] tag (u64)`
- **`AnimationStateRequest` (`3` fields):** `[1] asm (ResourceKey)`, `[2] state_name (string)`, `[3] actor_name (string)`

### Live Wire Volume (`ts4probe_output/macos/op_stats*.json`)
- **Total `ARB` (`op_type: 34`, `manager_id: 1`):** **`209` calls / `66,739` B** (`~319` B/op avg)
  - `live`: **`112` calls / `36,244` B**
  - `cas`: **`97` calls / `30,495` B**
  - `buildbuy`: **`0` calls**
- *(Note: `op_stats*.json` records aggregated counts/bytes only, not raw `arb_data` payload bytes.)*

---

## 5. End-to-End Flow & Clean-Room Notes for `OpenTS4-RS`
```
Python ASM request (asm ResourceKey + state_name + actor_name)
  → Simulation native S3AnimationModule (ArbPythonBindings / AsmPythonBindings)
  → DATA v0x0101 JAZZ (0x02D5DF13) state transition → selects CLIP (0x6B20C4F3)
  → DistributorOps op_type=34 (AnimationRequestBlock) over _omega.send (mgr 1)
  → Client Animation Engine evaluates _pilC3S_ v2 (30 FPS) onto RIG 3.1 + GEOM v15
```
- **Minimal node set for idle/walk/sit:** Implement `ClipEvalNode` (sample 30 FPS bone tracks by FNV-1 hash) + `BlendEvalNode` (crossfade) + `PoseEvalNode` (static hold) + optional `IkEvalNode` (seat/bed target alignment) — zero need to reimplement the full legacy Sims 3 graph before getting Sims moving on screen!
