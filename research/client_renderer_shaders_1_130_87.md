# Client Renderer, Shaders & Pipeline Map (Patch `1.130.87`)

Read-only architectural summary unifying macOS Client Mach-O (`The Sims 4`, `arm64`) RTTI with our verified `.precomp` and `Metal.metallib` shader specs.

**Companion docs:** [precomp_data_format.md](file:///Users/kyle/OpenTS4-RS/research/precomp_data_format.md) (`DATA` v`0x0101`, Snappy, render states, samplers) · [configs_legacy_and_gfx_ui.md](file:///Users/kyle/OpenTS4-RS/research/configs_legacy_and_gfx_ui.md) (`Shaders_Win32.precomp`, `Metal.metallib`) · [client_host_executables.md](file:///Users/kyle/OpenTS4-RS/research/client_host_executables.md)

---

## 1. Shader Packaging & Cross-Platform Parity

| Container / Backend | Location | Count | Codec / Format |
|---|---|---:|---|
| **`Shaders_Metal.precomp`** | `Contents/res/` (macOS) | **`27,955`** (`7,442` VS / `20,511` PS / `2` CS) | `DATA` v`0x0101` + Google Snappy → **MSL source (`HLSLcc`)** |
| **`Shaders_DX11.precomp`** | `Data/Client/res/` (Windows) | **`37,960`** | `DATA` v`0x0101` + Google Snappy → **`DXBC` bytecode** |
| **`Shaders_Win32.precomp`** | `Data/Client/res/` (Windows legacy) | `27,894` (`7,521` `VSHD` / `20,373` `PSHD`) | `SPKG` v2 (DX9) |
| **`Metal.metallib`** | `Contents/res/` (macOS) | **`333`** UI shaders | Compiled Metal AIR (`Scaleform::Render::Sims4::*`) |

- **`65,915 / 65,915`** (`100%`) of DX11 + Metal `.precomp` shader payloads decompress cleanly via standard Google Snappy (LEB128 length prefix).

---

## 2. Client Mach-O Rendering RTTI (`345` Symbols, `arm64`)

| Namespace | RTTI Symbols | Key Subsystems |
|---|---:|---|
| **`EA::Sims4::Renderer`** | **`158`** | Core frame graph, materials, lights, shadows, post-FX, `Precomp` binding |
| **`EA::Sims4::Terrain`** | **`79`** | Terrain mesh (`0xAE39399F`), terrain paint blending, snow/water depth |
| **`EA::Sims4::GameRenderer`** | **`33`** | `WallSurface`, `FloorSurface`, `SwarmRenderer`/`SwarmObject` (VFX), `SimIlluminator`, `WeatherManager`, `PickManager` |
| **`EA::Sims4::TexGen`** | **`23`** | Runtime CAS texture compositing (`RLE2` + `LRLE` + `RLES` specular layers) |
| **`EA::Sims4::Thumbnails`** | **`22`** | `ThumbnailRenderer`, `SimThumbnailData`, `CASPartThumbnailData`, `ThumbnailModelData`, `FamilyThumbnailData`, `WorldMapResource` |
| **`EA::Sims4::World`** | **`16`** | `.world` area rendering & camera/skybox hooks |
| **`EA::Sims4::Graphics`** | **`14`** | Device abstraction (Metal / DX11), `GraphicsRules.sgr` tier presets |

---

## 3. Core Constant Buffers & Texture Bindings

Verified global cbuffer strings inside macOS `The Sims 4` Mach-O (binding into `.precomp` `PrecompConstantBuffer` slots):
- **`RenderSystemCbuffer`** — view/proj matrices, camera pos, viewport, time
- **`EngineParamsDataCbuffer`** — global graphics rule/preset params & post-FX flags
- **`SeasonDataCbuffer`** — seasonal tinting, snow accumulation, foliage blend
- **`SkyDataCbuffer`** — driven by `.world` `WCLR` (`0x19301120` v14) + `0xBC80ED59` v3 sun/lighting params
- **`SimDropShadowCbuffer`** — Sim contact/drop shadow projection
- **`LightCbuffer`** — active scene lights (paired with `0x03B4C61D` `LITE` RCOL v3 object light rigs)

### Clean-Room SDL3 GPU / `wgpu` Mapping
1. **World/Lot Pass:** `Terrain` (`0xAE39399F`) + `WallSurface` / `FloorSurface` (from `LDNB` v3 `WallGraph` / `FloorPatternLayer` / `FloorElevationLayer`) + `MODL`/`MLOD` (`VRTF`/`VBUF`/`IBUF`/`MATD`).
2. **CAS / Sim Pass:** `GEOM` `v12`/`v15` (`64` B vertex stride) deformed by `BOND` → `BGEO` → `DMAP` and textured via `TexGen`-style offscreen compositing of `RLE2` (`DXT5`) + `LRLE` (`v0`/`V002`) + `RLES` specular.
3. **Environment / Effects:** `BasinWater` / pond plane + shadow map + `Swarm` VFX + `WCLR` sky/fog lighting.
4. **UI Composite:** Overlay either clean-room `egui`/SDL3 panels or a Ruffle `.gfx` → SWF shim (`UI.package` + `DefineExternalImage2` `.dds` atlases) on top of the 3D scene.
