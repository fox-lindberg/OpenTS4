# Deep Binary Archaeology: macOS `Simulation.dylib` (Patch `1.130.87`)

Strictly read-only symbol, RTTI, and instruction-level archaeology of macOS `Simulation.dylib` (universal `x86_64` + `arm64`, SHA-256 / content parity with `Simulation_x64.dll`), with targeted cross-checks against the main Client Mach-O (`The Sims 4`).

**Local RE tooling verified:** Ghidra **`12.2`** (`/opt/homebrew/opt/ghidra`, `JAVA_HOME=/opt/homebrew/opt/openjdk@25/...`), `/usr/bin/nm`, `/usr/bin/otool`, `/usr/bin/objdump`, `/usr/bin/c++filt`, `/usr/bin/strings`. *(Fast RTTI/symbol/pattern indexing was used instead of a slow full-binary Ghidra auto-analysis.)*

---

## 1. Export Surface & `EA::Sims4::*` RTTI Census (`arm64`)

### 6 Exported C ABI Functions (`nm -gU -arch arm64`)
| Address (`arm64`) | Export | Role |
|---:|---|---|
| `0x0000becc` | `_dllSetAutosaving` | Set autosave flag |
| `0x0000bedc` | `_dllGetAutosaving` | Query autosave flag |
| `0x0000bee8` | `_dllInit` | Initialize embedded CPython 3.7 + 41 built-in modules |
| `0x0000bf4c` | `_dllShutdown` | Tear down simulation & Python |
| `0x0000bf78` | `_load` | Bind simulation services & host interfaces |
| `0x00ca3580` | `_SetTelemetryTrampolineFunctions` | Register host telemetry callback table |

### `2,481` `EA::Sims4::*` RTTI Symbols Across `116` Namespaces
| Namespace | RTTI Symbols | Namespace | RTTI Symbols |
|---|---:|---|---:|
| **`EA::Sims4::Network`** | `953` | `EA::Sims4::World` | `15` |
| **`EA::Sims4::Persistence`** | `615` | `EA::Sims4::PythonPrimitives` | `12` |
| **`EA::Sims4::BuildBuy`** | `272` | `EA::Sims4::AreaInstance` | `11` |
| **`EA::Sims4::PathPlanner`** | `104` | `EA::Sims4::StateCheckList` | `11` |
| **`EA::Sims4::CAS`** | `88` | `EA::Sims4::ZoneInstance` | `11` |
| `EA::Sims4::Terrain` | `54` | `EA::Sims4::Commands` | `11` |
| `EA::Sims4::ResourceSystem` | `48` | `EA::Sims4::Geometry` | `11` |
| `EA::Sims4::Catalog` | `38` | `EA::Sims4::Footprints` | `8` |
| `EA::Sims4::Routing` | `34` | `EA::Sims4::DebugVisualization` | `5` |
| `EA::Sims4::Gameplay` | `32` | `EA::Sims4::Data` / `Objects` / `Python` | `4` each |
| `EA::Sims4::Placement` | `16` | `ZoneSession` / `Localization` / `Profiling` / `ECommerceServices` | `3` each |

*(Zero-import native module strings present in binary: `_action_primitive`, `_mdz`, `_persistence_primitives`, `_primitive`, **`_primitive.primitive_wrapper`**, `_social_module`.)*

---

## 2. `LDNB` v3 Reader / Writer (`BNDL` Bundle Container!)

**Big reveal:** Both `LDNB` (`0x424e444c`) and **`BNDL`** (`0x4c444e42`) are checked side-by-side in the `x86_64` slice of `Simulation.dylib` — **`LDNB` is literally endian-swapped `"BNDL"` (Bundle)!**

| File Offset (`x86_64` slice) | Pattern / Role |
|---:|---|
| `0x003b3376` | `cmp eax, 'BNDL'` / `cmp eax, 'LDNB'` (deserializer magic check) |
| `0x00ba290c` / `0x00ba2918` | `cmp eax, 'BNDL'` / `cmp eax, 'LDNB'` (section-table bundle reader) |
| `0x00ba2a1f` | `cmp [rdi], 'LDNB'` (header validation) |
| `0x00bb41b0` | `mov ..., 'LDNB'` (bundle writer / serializer) |

- Signature word **`0x9f5cff10`** (LE) appears **`8` times** in `Simulation.dylib` (`0x1ddc4e`, `0x1ddc5f`, `0x34fc31`, `0x4abee3`, `0x4ad1a2`, `0xb9f7a6`, `0xe6d6e0`, `0xe6d758`).
- **Lot architecture load state machine strings (`kState4_*`, `23` hits):**
  `kState4_LoadLotArchitecture_begin` → `kState4_PersistenceMan_begin_LoadLotArchitecture` → `kState4_OnLoadLotArchitectureComplete_enter` (`_success` / `_fail`) → `kState4_PersistenceMan_LoadLotArchitecture_success1` / `_success2` / `_ExistingLot_fail` / `_timeout` → `kState4_CompleteLotArchitecture_enter`.
- *(Main Client Mach-O has `0` `LDNB`/`LotArch` strings — lot architecture persistence lives inside `Simulation.dylib`.)*

---

## 3. `ARB` / `JAZZ` Native Glue (`318` `Sims3::Animation::*` Classes!)

**Biggest architectural find:** The Sims 3's C++ animation engine still powers The Sims 4 verbatim inside `Simulation.dylib` (`324` total `Sims3::*` RTTI symbols: **`318` `Sims3::Animation`**, `3` `Sims3::ResourceMan`, `2` `Sims3::Application`, `1` `Sims3::Utility`):

- **Python-to-Native Managers (`EA::Sims4::S3AnimationModule`):**
  - `InstanceManager<Sims3::Animation::AnimationRequestBlock, ..., ArbPythonBindings>`
  - `InstanceManager<Sims3::Animation::ASM::AnimationStateMachine, ..., AsmPythonBindings>`
- **ASM / `JAZZ` Resource Stack:**
  - `Sims3::Animation::ASM::AnimationStateMachine`
  - `Sims3::Animation::ASM::AnimationStateMachineContents`
  - `Sims3::Animation::ASM::AnimationStateMachineResource` / `AnimationStateMachineResourceFactory`
  - `Sims3::Animation::ASM::BallisticControllerOp` / `ReferenceMotionControllerOp`
- **Blend Graph Eval Nodes:**
  - `ClipEvalNode`, `PoseEvalNode`, `BlendEvalNode`, `AddEvalNode`, `IkEvalNode`, `BallisticController`
- **Native Clip Event Types (`ClipEventBase<id, size>`):**
  - `SoundEvent`, `CensorEvent`, `EffectEvent`, `ParentEvent`, `ScriptEvent`, plus event IDs `1, 10, 12, 13, 14, 16, 17, 20, 21, 22, 24, 27`
- **Network Wire Boundary:** `EA::Sims4::Network::AnimationStateRequest` (`ARB` op `34`), `SetActorStateMachineParams`.

---

## 4. Dormant, Olympus, `omega` & Apple Silicon Internals

- **Full `omega::` transport stack (`79` RTTI hits):** `omega::Connection`, `omega::Socket`, `omega::PacketSocket`, `omega::FauxStreamSocket`, `omega::ObjectManager`, `omega::ConnectionManager`, `omega::ObjectImpl`, `omega::ObjectProxy`, `EA::Sims4::PkgOmegaPDUMsg`.
- **Multiplayer / Olympus surviving docstrings:**
  - `send_cohab_invitation(inviterSessionId, accepterId, numSlots, householdId)`
  - `get_zone_by_session_id(int) -> int`
  - `y#:post_wall` + `MSG_SOP_POST_WALL`
  - `send_relationship_handshake`
- **Native GSI hooks (`25` hits):** `GSIData`, `GSI_DATA`, `GSI_Open`, `MSG_GSI_OPEN`, `"Load the last persisted GSI state as a bytes object"`, `"Failed to find ZoneSessionContext for [SessionId: %llx] during call to ops.load_gsi()."`
- **Apple Silicon identifier:** `ea.maxis.sims4.15.macarm64`

---

## 5. High-Value Takeaways for `OpenTS4-RS`
1. **Treat `LDNB` as `BNDL`:** Use the 4 exact reader/writer offsets above (`0x3b3376`, `0xba290c`, `0xba2a1f`, `0xbb41b0`) if you want Ghidra 12.2 to decompile the exact `33`–`34` section enum table later.
2. **Animation architecture is clean & classic:** `ClipEvalNode` → `BlendEvalNode` / `AddEvalNode` → `IkEvalNode` + `Sound`/`Effect`/`Parent`/`Script`/`Censor` events, driven directly by `DATA` v`0x0101` `JAZZ` ASMs.
3. **Only 6 C ABI entrypoints** separate the host executable from the entire simulation + Python 3.7 engine.
