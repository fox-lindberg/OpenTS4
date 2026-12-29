# The Sims 4 Client Configs, Legacy DX9 Shaders & Scaleform GFx UI (Patch `1.130.87`)

Read-only summary of three remaining static client layers:
1. **`GraphicsRules.sgr` & `GraphicsCards.sgr`** (Windows vs. macOS)
2. **`Shaders_Win32.precomp`** (legacy DX9 `SPKG` v2 container)
3. **`UI.package` & `Metal.metallib`** (Scaleform GFx v15 UI layer)

---

## 1. Client Graphics Configs (`GraphicsRules.sgr` & `GraphicsCards.sgr`)

### Cross-Platform Diff (macOS vs. Windows)
- **`GraphicsRules.sgr`** (`897` lines macOS / `901` lines Windows): **Identical rules** on both platforms! The only diff is CRLF line endings plus a 4-line `#<~~~~~~~~ ... #>~~~~~~~~` trailer comment appended on Windows.
- **`GraphicsCards.sgr`**: **Identical vendor/card database** on both platforms (same CRLF + trailer difference on Windows).
- **`Ts4CommonRules.sgr`**: Already verified **identical** after LF normalization in the initial build comparison.

### `GraphicsCards.sgr` Summary
- **11 vendors:** `ATI` (`0x1002`), `NVIDIA` (`0x10B4`), `Intel` (`0x8086`), `Matrox` (`0x102B`), `S3` (`0x5333`), `VirtualBox` (`0x80EE`), `VMWare` (`0x15AD`), `Parallels` (`0x1AB8`), `Google` (`0x0000`), `Microsoft` (`0x1414`), `Apple` (`0x106B` — includes `Apple A12Z`, `M1`, `M1 Max`, `M1 Pro`).
- **`2,028` GPU entries** mapped to 5 tiers:
  - `$cardLevelLow`: `845`
  - `$cardLevelMedium`: `445`
  - `$cardLevelUber`: `298`
  - `$cardLevelLowmedium`: `231`
  - `$cardLevelHigh`: `209`

### `GraphicsRules.sgr` Engine Properties (`21` `setProp $ConfigGroup` Keys)
Includes `Ts4CommonRules.sgr` and maps GPU/CPU/RAM detection to engine config properties:
- **Memory & culling:** `CacheBudget`, `DeformerMapsCacheBudget`, `FreePhysicalMemoryThresholdMB`, `MaxRecommendedProtectedSims`, `ObjectLODBias`, `ObjectLODInterestBias`, `ObjectSizeCullFactor`, `WallCutoutAtlasSize`
- **Shadows & fog/clip:** `RenderShadowMode`, `ShadowColorFormatWorkaround`, `ShadowMapAllowNullColor`, `ShadowMapForceDF16Available`, `ClipPlaneExponent`, `ClipPlaneZoomClose`, `ClipPlaneZoomDistant`, `FogCurveModifier`
- **Threading & fallback:** `RenderMultithreadingEnabled`, `RenderD3DThreadingEnabled`, `EnableSoftwareSkinning`, `IsMinSpec`, `ReportOldGraphicsDriver`

---

## 2. Legacy DX9 Shader Container: `Shaders_Win32.precomp` (`SPKG` v2)

| Metric | `Shaders_Win32.precomp` (DX9) | `Shaders_DX11.precomp` (DX11) | `Shaders_Metal.precomp` (Metal) |
|---|---|---|---|
| **Size** | `105,816,323` B (`0x64ea103`) | `80,184,071` B (`0x4c78307`) | `83,008,257` B (`0x4f29b01`) |
| **Container** | **`SPKG` v2** (tagged chunks) | `DATA` v`0x0101` | `DATA` v`0x0101` |
| **Compression** | None (raw inline bytecode) | Standard Google Snappy | Standard Google Snappy |
| **Shader Payload** | **`VSHD` (`7,521`) + `PSHD` (`20,373`)** = `27,894` SM 3.0 (`00 03 fe ff`) | `7,947` VS + `30,009` PS + `4` CS = `37,960` `DXBC` SM 5.0 | `7,442` VS + `20,511` PS + `2` CS = `27,955` `HLSLcc` MSL |

- **Top-level layout of `Shaders_Win32.precomp`:**
  - `0x00`: `"SPKG"`, `version = 2` (`u32`)
  - `0x08`: `SHDB` chunk (`49,515,538` B) — starts with `LINK` record followed by raw `VSHD` (`vs_3_0`) and `PSHD` (`ps_3_0`) shader bytecode blocks
  - `0x2f38c22`: `SMDB` / `SMPS` section (shader/effect metadata database)
- **What changed DX9 → DX11/Metal:** EA replaced the flat, uncompressed `SPKG` v2 chunk container with the self-relative **`DATA` v`0x0101`** schema container (shared with `SIMDATA` and `COMBINED_TUNING`) and **Snappy-compressed** per-shader payloads, shrinking file size by ~20–24% while adding full schema reflection.

---

## 3. Scaleform GFx UI Layer (`UI.package` + `Metal.metallib`)

### `Data/Client/UI.package` (`181,754,750` B, `1,455` entries)
The only `UI*.package` archive in base `Data/Client/`. Compression: **`zlib` (`1,357`)**, **`uncompressed` (`98`)**.

| Type ID | Count | Role |
|---|---:|---|
| `0x00b2d882` | `732` | `DDS` UI textures / icons / atlases |
| **`0x62ecc59a`** | **`258`** | **Scaleform `GFX` v15 movies** (`magic = b"GFX\x0f"`) |
| `0x669499dc` | `234` | Companion UI metadata/layout resources |
| `0x0333406c` | `231` | XML / config definitions |

- **Sample GFx movies:** `I=0x331b9ad39f6f947f` (`804` B decompressed, `zlib` in DBPF, inner `GFX\x0f` version `15`), `I=0x8be04420c31f2129` (`804` B, `GFX\x0f` version `15`).

### `Metal.metallib` UI Shaders (Cross-Reference)
- `Contents/res/Metal.metallib` (`1,384,777` B, `MTLB` v`1.2.4`) holds **333 compiled functions** (`66` vertex, `267` fragment) used exclusively by **Scaleform GFx** (`Scaleform::Render::Sims4::MetalMeshBuffer` & `TextureManagerMETAL` in `The Sims 4` client binary) — including textured quads (`VTexTG`/`FTexTG`), color transforms (`Cxform`), blend modes (`FBlendLighten`/`Darken`/`Overlay`/`Hardlight`/`Difference`), displacement maps, and `CopyPixels`.
- **Wire tie-in:** UI actions and updates flow through `UI_pb2` (`122` messages, `21` enums), `Dialog_pb2` (`60` messages), and `Consts_pb2.MessageTypes` (`320` IDs), dispatched via `DistributorOps_pb2.Operation.Type.UI_UPDATE = 16` over `_omega.send` (see [wire_boundary_protos.md](file:///Users/kyle/OpenTS4-RS/research/wire_boundary_protos.md)).

---

## 4. OpenTS4-RS Takeaways
- **One set of `.sgr` rules works on both macOS and Windows** (identical logic, 11 vendors, 2,028 cards).
- **Skip `SPKG` v2 (`Shaders_Win32.precomp`)** unless DX9 legacy support is ever desired — `DATA` v`0x0101` covers both modern DX11 and Metal.
- **UI compatibility** requires either a Scaleform GFx v15 player/translator for the `258` `0x62ecc59a` movies in `UI.package` or a clean replacement UI speaking `UI_pb2` / `Dialog_pb2` / `MessageTypes`.
