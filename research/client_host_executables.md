# The Sims 4 Client Host Executables: `TS4_x64.exe` vs. macOS `The Sims 4` (Patch `1.130.87`)

Read-only architectural comparison of the two client host executables. No binaries were modified, and DRM/activation internals were intentionally skipped.

**Targets inspected:**
- Windows: `~/OpenTS4-RS/iwin/The Sims 4/Game/Bin/TS4_x64.exe` (`45,191,536` B, SHA-256 `78222aeee942128060cf769986ad7ebd607bf626ce14feda03c586ee51e7a44f`)
- macOS: `/Applications/EA Games/The Sims 4.app/Contents/MacOS/The Sims 4` (`~86 MB` universal `x86_64` + `arm64`, UUID `2DEDCE32-69B5-351C-9890-0D3A91A626D2`)

---

## 1. Binary Layout, Sections & Platform Differences

| Property | Windows `TS4_x64.exe` (PE32+) | macOS `The Sims 4` (Mach-O universal) |
|---|---|---|
| **Architecture** | `amd64` (`x86_64`) | `x86_64` + `arm64` (`minos 11.0`, SDK `15.5`) |
| **File Size** | `45,191,536` B (~43.1 MiB) | `~86 MB` (fat binary) |
| **Code Segment** | `.text`: `31,348,460` B (~29.9 MiB) | `__TEXT` (`arm64`): `42,057,728` B (~40.1 MiB) |
| **Read-Only Data** | `.rdata`: `10,516,830` B | `__DATA_CONST` (`arm64`): `1,572,864` B |
| **Writable Data** | `.data`: `1,865,484` B (raw `1,267,712` B) | `__DATA` (`arm64`): `245,760` B |
| **Entry Point** | RVA `0x2bac000` (`.ooa`, `2,048` B wrapper) | `entryoff = 7,144` (`__TEXT`) |
| **Static Imports / Links** | Only `Core/Activation64.dll` (ordinals `100`, `101`); system DLLs resolved dynamically | `libActivation.dylib` + `Metal` (weak), `QuartzCore`, `IOKit`, `CoreAudio`/`AudioUnit`/`AudioToolbox`, `Cocoa`/`AppKit`, `Security`, `SystemConfiguration`, `libz` |
| **C++ RTTI Retained?** | **No** (`0` MSVC `.?AV*` names) | **Yes** (**`3,901`** `EA::Sims4::*` + **`1,407`** `Scaleform::*` Itanium RTTI symbols!) |
| **Exports** | Stripped | Only `__mh_execute_header` (`1` export) |

> **Key research advantage:** Because macOS retains full Itanium C++ RTTI (`EA::Sims4::*` and `Scaleform::*`) while Windows `TS4_x64.exe` strips RTTI and wraps its entrypoint in `.ooa`, **macOS is far cleaner for architectural mapping** while **Windows `Simulation_x64.dll` is far cleaner for Python native module exports** (47 exports vs. 6 on macOS).

---

## 2. Simulation Bootstrap & 6-Export ABI Wiring

Neither host executable statically links the simulation engine (`Simulation_x64.dll` / `Simulation.dylib`) or Python runtime (`python37_x64.dll` / `libpython370.dylib`). Both dynamically load the simulation module at runtime and resolve the exact same C ABI functions:

**Verified strings present in BOTH `TS4_x64.exe` and macOS `The Sims 4`:**
- `dllInit`
- `dllShutdown`
- `dllGetAutosaving`
- `dllSetAutosaving`
- `SetTelemetryTrampolineFunctions`
- *(plus `load` in the simulation library export table — see [simulation_native_modules.md](file:///Users/kyle/OpenTS4-RS/research/simulation_native_modules.md))*

**Adjacent host configuration & interface strings (macOS `@0x516be3f`):**
- Config/budget keys: `LoadLotTimeoutSeconds`, `ResourceCacheBaseBudget`, `ResourceCacheOverflowBudget`, `ResourcePreloadBudget`, `TelemetryOn`, `DebugBreak`
- Runtime services: `Errors`, `ProfilerMan`
- Cross-boundary interfaces: `(CasToClientIFace)`, `(CasToZoneIFace)`, `(ObjectControlRequestIFace)`

---

## 3. Client Engine Subsystem Map (`EA::Sims4::*` RTTI on macOS)

Counts below are approximate unique classes (halved across the universal `x86_64` + `arm64` slices):

| Subsystem Namespace | ~Classes | Ties To |
|---|---:|---|
| `EA::Sims4::Network` | `~969` | `generated.zip` protobufs (`1,432` msgs), `_omega.send`, `DistributorOps` |
| `EA::Sims4::BuildBuy` | `~548` | `_buildbuy` (`93` methods), `BuildBuy_pb2` |
| `EA::Sims4::Persistence` | `~533` | `GameplaySaveData_pb2`, `FileSerialization_pb2`, saves |
| `EA::Sims4::ClientApp` | `~392` | Main app lifecycle, Cocoa shell (`Sims4Application`, `Sims4Window`, `Sims4View`) |
| `EA::Sims4::UGCNetwork` | `~239` | Gallery / Tray / `Exchange_pb2` |
| `EA::Sims4::CAS` + `CASEngine` | `~290` | `_cas` (`35` methods), `CASP`, `Outfits_pb2` |
| `EA::Sims4::Renderer` + `GameRenderer` + `Graphics` + `TexGen` + `Thumbnails` | `~271` | `DATA` v`0x0101` `.precomp` shaders (`RenderSystemCbuffer`, `LightCbuffer`), Metal / DX11 |
| `EA::Sims4::UI` + **`Scaleform::*`** | `~95` (+ `1,407` SF) | `UI.package` (`258` `GFX` v15 movies), `Metal.metallib` (`333` shaders), `UI_pb2` |
| `EA::Sims4::Terrain` | `~85` | `_terrain` (`12` methods), `.world` areas |
| `EA::Sims4::CreativeTools` + `UserTools` | `~140` | Build/Buy & CAS manipulation tools |
| `EA::Sims4::Routing` | `~58` | `_pathing` (`55` methods), `Routing_pb2` |
| `EA::Sims4::ResourceSystem` | `~51` | DBPF 2.1, `Resource.cfg`, `_resourceman` |
| `EA::Sims4::Catalog` | `~50` | `OBJD` / `OBJC` catalog definitions |
| `EA::Sims4::GameAudio` | `~40` | `0x01A527DB` (`SNR` EALayer3 v2), `0x01EEF63A` (`SNS`), `0xFD04E3BE` (`AUDT`), `Audio_pb2` |
| `EA::Sims4::Objects` / `World` / `Video` / `Commands` / `Metrics` | `~98` | Scene graph, `.world` areas, VP6 video, console commands, telemetry |

*(Visible CLI flag strings on macOS include `-f`, `-w`, `-no_tutorial`, `-noupnp`.)*

---

## 4. OpenTS4-RS Big Picture
The entire Sims 4 `1.130.87` client+simulation architecture is now completely mapped in [research/](file:///Users/kyle/OpenTS4-RS/research):
- **Shared binary container:** `DATA` v`0x0100`/`0x0101` powers **`.precomp` shaders**, **`SIMDATA`**, and **`COMBINED_TUNING`**.
- **Shared archive/compression layer:** DBPF 2.1 + `zlib` (`0x5A42`) + EA RefPack/QFS (`0xFFFF`) + `0xFFE0` deleted tombstones + `Resource.cfg` priority stack.
- **Shared hash:** Lowercase **FNV-1 32-bit** (`seed = 0x811c9dc5`, `prime = 0x01000193`) powers `.precomp` unhashing, `RIG` bones (`23,407/23,407`), and `CLIP` bone references.
- **Clean simulation boundary:** 6-function host C ABI + 41 built-in native Python modules + single-funnel `_omega.send` protobuf wire boundary (`57` `*_pb2` modules, `1,432` messages).
- **Zero Cython disassembly needed:** All 4 Cython `0.29.21` extensions still ship full pure-Python `.pyc` fallbacks inside `simulation.zip`.
