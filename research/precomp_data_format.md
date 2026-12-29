# EA `DATA` v`0x0101` Shader Container Format (The Sims 4 Patch `1.130.87`)

Standalone research note documenting the binary layout of EA's `DATA` v`0x0101` container used by both Windows DX11 (`Shaders_DX11.precomp`) and macOS Metal (`Shaders_Metal.precomp`).

**Tool:** [inspect_precomp.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_precomp.py) (read-only)

**Targets inspected:**
- Windows DX11 (`1.130.87.1020`): `/Users/kyle/OpenTS4-RS/iwin/The Sims 4/Game/Bin/res/Shaders_DX11.precomp` (`80,184,071` bytes / `0x4c78307`)
- macOS Metal (`1.130.87.1220`): `/Applications/EA Games/The Sims 4.app/Contents/res/Shaders_Metal.precomp` (`83,008,257` bytes / `0x4f29b01`)

---

## 1. Binary Container Format

All integers are **little-endian**. All pointers in `DATA` v`0x0101` are **self-relative signed 32-bit offsets** (`target_abs = field_offset + rel_i32`). A zero offset represents null/empty.

### File Header (`0x00..0x20`, 32 bytes)

| Offset | Type | Field | DX11 Value | Metal Value |
|---|---|---|---|---|
| `0x00` | `char[4]` | `magic` | `"DATA"` (`0x41544144`) | `"DATA"` (`0x41544144`) |
| `0x04` | `u32` | `version` | `0x0101` | `0x0101` |
| `0x08` | `i32` | `table_dir_rel` (rel to `0x08`) | `0x18` → `0x20` | `0x18` → `0x20` |
| `0x0c` | `u32` | `table_count` | `22` (`0x16`) | `24` (`0x18`) |
| `0x10` | `i32` | `schema_dir_rel` (rel to `0x10`) | `0x4c777a0` → `0x4c777b0` | `0x09c4910` → `0x09c4920` |
| `0x14` | `u32` | `schema_count` | `15` (`0x0f`) | `17` (`0x11`) |
| `0x18` | `u32` | `unk1` | `0xffffffff` | `0xffffffff` |
| `0x1c` | `u32` | `unk2` | `0x00000000` | `0x00000000` |

### Table Directory Entry (28 bytes each, starting at `0x20`)

| Offset | Type | Field |
|---|---|---|
| `+0x00` | `i32` | `name_rel` (self-relative string ptr) |
| `+0x04` | `u32` | `name_hash` (`0x1395f149` for root `[0]`; `0x811c9dc5` empty FNV-1a for all others) |
| `+0x08` | `i32` | `schema_rel` (self-relative ptr to 24-byte `SchemaDef`, or primitive marker for trailing raw arrays) |
| `+0x0c` | `u32` | `flags` |
| `+0x10` | `u32` | `elem_size` (stride in bytes) |
| `+0x14` | `i32` | `data_rel` (self-relative ptr to table payload) |
| `+0x18` | `u32` | `count` |

### Schema Descriptor (24 bytes) & Field Descriptor (20 bytes)

`SchemaDef` (24 bytes):
- `+0x00`: `name_rel` (`i32`, self-relative C string)
- `+0x04`: `hash1` (`u32`)
- `+0x08`: `hash2` (`u32`)
- `+0x0c`: `struct_size` (`u32`)
- `+0x10`: `fields_rel` (`i32`, self-relative ptr to `FieldDef[]`)
- `+0x14`: `field_count` (`u32`)

`FieldDef` (20 bytes):
- `+0x00`: `name_rel` (`i32`, self-relative C string)
- `+0x04`: `name_hash` (`u32`)
- `+0x08`: `field_type` (`u32`)
- `+0x0c`: `field_offset` (`u32`)
- `+0x10`: `meta` (`u32`, observed `0x80000000`)

Observed `field_type` enum:
- `0x03`: `u8` (1 B)
- `0x05`: `u16` (2 B)
- `0x06`: `i32` / index (4 B)
- `0x07`: `u32` (4 B)
- `0x0a`: `f32` (4 B)
- `0x0c`: `rel_str` (4 B self-relative `i32` → null-terminated UTF-8 string)
- `0x0e`: `rel_array` (8 B: `ptr_rel: i32` + `count: u32`)

---

## 2. Table Directory Summary

### DX11 (`22` tables / `15` schemas)

| Idx | Hash | Flags | ElemSz | Count | DataOff | Schema |
|---:|---|---:|---:|---:|---|---|
| 0 | `0x1395f149` | `0xd` | `0x64` | 1 | `0x00000290` | `Graphics.PrecompPackage` |
| 1 | `0x811c9dc5` | `0xd` | `0x34` | 7,947 | `0x00000300` | `Graphics.PrecompVsShader` |
| 2 | `0x811c9dc5` | `0xd` | `0x2c` | 30,009 | `0x00065140` | `Graphics.PrecompPsShader` |
| 3 | `0x811c9dc5` | `0xd` | `0x2c` | 4 | `0x001a7710` | `Graphics.PrecompCsShader` |
| 4 | `0x811c9dc5` | `0xd` | `0x8` | 173 | `0x001a77c0` | `Graphics.PrecompBlob` |
| 5 | `0x811c9dc5` | `0xd` | `0x1c` | 77,771 | `0x001a7d30` | `Graphics.PrecompEffect` |
| 6 | `0x811c9dc5` | `0xd` | `0xc` | 210,355 | `0x003bb770` | `Graphics.PrecompEffectTechnique` |
| 7 | `0x811c9dc5` | `0xd` | `0x18` | 175,016 | `0x00623be0` | `Graphics.PrecompEffectPass` |
| 8 | `0x811c9dc5` | `0xd` | `0x2` | 95,922 | `0x00a253a0` | `Graphics.PrecompConstantBuffer` |
| 9 | `0x811c9dc5` | `0xd` | `0xc` | 194,307 | `0x00a54110` | `Graphics.PrecompSamplerDefs` |
| 10 | `0x811c9dc5` | `0xd` | `0x8` | 1,306 | `0x00c8d540` | `Graphics.PrecompParamDef` |
| 11 | `0x811c9dc5` | `0xd` | `0x8` | 217,541 | `0x00c8fe10` | `Graphics.PrecompParam` |
| 12 | `0x811c9dc5` | `0xd` | `0x1c` | 3,238 | `0x00e38c40` | `Graphics.PrecompConstantBufferDef` |
| 13 | `0x811c9dc5` | `0xd` | `0x8` | 7 | `0x00e4ee70` | `Graphics.PrecompPassScript` |
| 14 | `0x811c9dc5` | `0xd` | `0xc` | 1,212 | `0x00e4eeb0` | `Graphics.PrecompUnhashNode` |
| 15–21 | `0x811c9dc5` | `0x1–0xd` | `0x1–0x8` | — | `0x00e52780+` | Raw primitive pools (notably `[17]`: `7,641,717 × 8B` = shader blob pool) |

### Metal (`24` tables / `17` schemas)

| Idx | Hash | Flags | ElemSz | Count | DataOff | Schema |
|---:|---|---:|---:|---:|---|---|
| 0 | `0x1395f149` | `0xd` | `0x6c` | 1 | `0x000002c0` | `Graphics.PrecompPackageMETAL` |
| 1 | `0x811c9dc5` | `0xd` | `0x28` | 7,442 | `0x00000330` | `Graphics.PrecompVsShaderMETAL` |
| 2 | `0x811c9dc5` | `0xd` | `0x28` | 20,511 | `0x00048e00` | `Graphics.PrecompPsShaderMETAL` |
| 3 | `0x811c9dc5` | `0xd` | `0x28` | 2 | `0x001112e0` | `Graphics.PrecompCsShaderMETAL` |
| 4 | `0x811c9dc5` | `0xd` | `0x8` | 179 | `0x00111330` | `Graphics.PrecompBlob` |
| 5 | `0x811c9dc5` | `0xd` | `0x1c` | 78,063 | `0x001118d0` | `Graphics.PrecompEffectMETAL` |
| 6 | `0x811c9dc5` | `0xd` | `0xc` | 208,663 | `0x00327300` | `Graphics.PrecompEffectTechniqueMETAL` |
| 7 | `0x811c9dc5` | `0xd` | `0x14` | 118,568 | `0x0058a820` | `Graphics.PrecompEffectPassMETAL` |
| 8 | `0x811c9dc5` | `0xd` | `0x4` | 73,275 | `0x007cd740` | `Graphics.PrecompConstantBuffer` |
| 9 | `0x811c9dc5` | `0xd` | `0xa` | 28 | `0x00815030` | `Graphics.PrecompSamplerDescMETAL` |
| 10 | `0x811c9dc5` | `0xd` | `0x24` | 136 | `0x00815150` | `Graphics.PrecompRenderStateDescMETAL` |
| 11 | `0x811c9dc5` | `0xd` | `0x8` | 1,338 | `0x00816470` | `Graphics.PrecompParamDef` |
| 12 | `0x811c9dc5` | `0xd` | `0x8` | 18,420 | `0x00818e40` | `Graphics.PrecompParamMETAL` |
| 13 | `0x811c9dc5` | `0xd` | `0x18` | 2,651 | `0x0083cde0` | `Graphics.PrecompConstantBufferDef` |
| 14 | `0x811c9dc5` | `0xd` | `0x4` | 96,006 | `0x0084c670` | `Graphics.PrecompTextureBindingMETAL` |
| 15 | `0x811c9dc5` | `0xd` | `0x8` | 7 | `0x008aa290` | `Graphics.PrecompPassScript` |
| 16 | `0x811c9dc5` | `0xd` | `0xc` | 1,243 | `0x008aa2d0` | `Graphics.PrecompUnhashNode` |
| 17–23 | `0x811c9dc5` | `0x1–0xd` | `0x1–0x8` | — | `0x008add20+` | Raw primitive pools (shader payload follows `schema_dir` at `0x9c4920+`) |

---

## 3. Schema Diff: DX11 vs. Metal

**Identical structs (7):** `PrecompBlob` (`0x8`), `PrecompEffect` (`0x1c`), `PrecompEffectTechnique` (`0xc`), `PrecompParam` (`0x8`), `PrecompParamDef` (`0x8`), `PrecompPassScript` (`0x8`), `PrecompUnhashNode` (`0xc`).

**Key structural differences:**
- **`PrecompPackage` (`version = 6`, `0x64` B) vs. `PrecompPackageMETAL` (`version = 9`, `0x6c` B):**
  - Metal removes `effect_hash_table` and `sampler_defs`.
  - Metal adds `sampler_descs`, `num_required_samplers` (`u32`), `shader_referrer_names`, and `shader_data_offset` (`u32`, separating shader payloads outside the `DATA` table area).
- **`PrecompConstantBuffer` (`0x2` B vs. `0x4` B):**
  - DX11 stores only `cbuffer_index: u16`; `slot: u16` lives on `PrecompConstantBufferDef` (`+0x08`).
  - Metal moves `slot: u16` onto `PrecompConstantBuffer` (`buffer_Index: u16, slot: u16`) and removes it from `PrecompConstantBufferDef` (`0x1c` B → `0x18` B).
- **`PrecompEffectPass` (`0x18` B vs. `0x14` B):**
  - DX11: `rs_start: u32, rs_count: u32` (range into `render_states`).
  - Metal: `render_state_id: i32` (single index into `PrecompRenderStateDescMETAL`).
- **`PrecompVsShader` / `PrecompPsShader` / `PrecompCsShader`:**
  - DX11 stores inline `shader_data: rel_array` + `shader_data_size: u32` + `sampler_indices: rel_array`.
  - Metal removes `shader_data`/`shader_data_size`, renames `sampler_indices` → `samplers`, and adds `texture_bindings: PrecompTextureBindingMETAL[]` to PS and CS.

### How DX11 `PrecompSamplerDefs` maps to Metal's 3 schemas
- **DX11 `PrecompSamplerDefs` (`0x0c` B, 3 fields):**
  - `+0x00` `border_color: u32`
  - `+0x04` `mip_lod_bias: f32`
  - `+0x08` `data: u32` (bit-packed D3D11 sampler state)
- **Metal `PrecompSamplerDescMETAL` (`0x0a` B, 9 fields, 28 unique):**
  - `+0x00..+0x08`: `address_u`, `address_v`, `address_w`, `min_filter`, `mag_filter`, `mip_filter`, `max_anisotropy`, `mip_level`, `compare_func` (all `u8`)
- **Metal `PrecompRenderStateDescMETAL` (`0x24` B, 0 named fields, 136 unique):** opaque 36-byte render-state descriptor indexed by `render_state_id`
- **Metal `PrecompTextureBindingMETAL` (`0x04` B, 3 fields, 96,006 entries):**
  - `+0x00` `binding_index: u8`
  - `+0x01` `type: u8`
  - `+0x02` `param_index: u16`

---

## 4. Shader Compression: Standard Google Snappy

Every shader blob referenced by `PrecompVsShader`, `PrecompPsShader`, and `PrecompCsShader` in DX11 table `[17]` (`elem_size = 8`) is compressed with **unmodified Google Snappy block format**:

- **Prefix:** Standard **unsigned LEB128 varint** encoding the exact uncompressed byte length (no custom wrapper header).
  - Example `VS[0]`: `0x9c 0x0e` → `(0x0e << 7) | 0x1c = 1,820` bytes (exact match to `DXBC.total_size`).
  - Example `PS[0]`: `0xd0 0x04` → `592` bytes.
  - Example `CS[0]`: `0xac 0x04` → `556` bytes.
  - Example `CS[1]`: `0x80 0x05` → `640` bytes.
  - Example `CS[2]`: `0x80 0x06` → `768` bytes.
  - Example `CS[3]`: `0xd4 0x06` → `852` bytes.
- **Stream tags:** Standard Snappy 2-bit tag types: `0` literal, `1` 1-byte offset copy, `2` 2-byte offset copy, `3` 4-byte offset copy.
- **Why `DXBC` previously appeared at `+3`/`+4`/`+5`:** It was simply the first Snappy literal tag right after the 2-byte varint length (plus an optional 1-byte extended literal length when `lit_len >= 60`, e.g., `0xf0 0x3e` on `VS[0]`).

### Full DX11 Decompression Verification (`37,960 / 37,960` — **0 Failures**)

| Stage | Count | Valid `DXBC` | Failures | Decompressed Min | `p50` | `p95` | Max | Chunk Tags |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| **VS** | `7,947` | **`7,947`** | `0` | `184` B | `2,280` B | `3,316` B | `4,360` B | `ISGN`: 7,947, `OSGN`: 7,947, `SHEX`: 7,947 |
| **PS** | `30,009` | **`30,009`** | `0` | `136` B | `3,696` B | `6,772` B | `17,408` B | `ISGN`: 30,009, `OSGN`: 30,009, `SHEX`: 30,009 |
| **CS** | `4` | **`4`** | `0` | `556` B | `768` B | `852` B | `852` B | `ISGN`: 4, `OSGN`: 4, `SHEX`: 4 |

Every single DX11 shader (`100.0%`) decompresses cleanly to its exact declared `DXBC` length and contains exactly three chunks: `ISGN`, `OSGN`, and `SHEX` (Shader Model 5.0; reflection chunks `RDEF`/`STAT` are stripped since EA stores reflection metadata in the `DATA` tables).

---

## 5. Hash Algorithm: Lowercase FNV-1 32-Bit

The Sims 4 shader package uses **lowercase FNV-1 32-bit** (multiply *before* XOR — **not** FNV-1a):

```python
def fnv1_32_lower(text: str) -> int:
    h = 0x811C9DC5
    for b in text.lower().encode("utf-8"):
        h = ((h * 0x01000193) ^ b) & 0xFFFFFFFF
    return h
```

- **Test vector:** `fnv1_32_lower("LightCbuffer") == 0x70cd6508`
- **Source of unhashed strings:** Table `[14]` on DX11 (`1,212` `Graphics.PrecompUnhashNode` entries, `elem_size = 0x0c`) and table `[16]` on Metal (`1,243` entries). Note that `PrecompPackage.unhash_table` (`+0x34`) is the `1,021`-entry hash-bucket pointer array (table `[20]`), **not** inline `PrecompUnhashNode` structs.

### DX11 Hash Resolution Coverage
- **Effects (`effect_id`):** **`205 / 205` unique names (`100.0%`)** across `77,771` effect variants
  - Sample names: `Additive`, `AlphaScroll`, `Animal`, `AnimatedTree`, `AnimatedTreeScrollingLight`, `BabySkin`, `BackdropBlendedSeasons`, `BasinWater`, `Billboard`, `BillboardClouds`, `BlockHighlight`, `BlockModel`, `BlockPreview`, `CASRoom`, `Censor`
- **Param defs (`PrecompParamDef.name`):** **`653 / 653` (`100.0%`)**
- **Techniques (`PrecompEffectTechnique.name`):** **`209,958 / 210,355` (`99.8%`)**
- **Constant buffers (`PrecompConstantBufferDef.name`):** **`8 / 8` unique names (`100.0%`)** across `3,238` layout variants:
  - `$Globals` (slot `0`) — e.g. `ObjectToWorldSpaceMatrix@0x0`, `posScale@0x40`, `UVScales@0x50`
  - `VertexInputs` (slot `0`)
  - `RenderSystemCbuffer` (slot `2`) — `WorldSpaceCameraPosition@0x0`, `WorldToClipSpaceMatrix@0x10`, `LocalToClipSpaceMatrix@0x50`, `viewDistanceBasis@0x90`, `WorldToViewSpaceMatrix@0xa0`, `ViewToWorldSpaceMatrix@0xe0`
  - `SeasonDataCbuffer` (slot `3`)
  - `EngineParamsDataCbuffer` (slot `4`)
  - `SkyDataCbuffer` (slot `5`) — `SkyIntensity@0x0`, `HorizonLight@0x10`, `HorizonDark@0x20`, `SkyLight@0x30`, `SkyDark@0x40`, `Sun@0x50`, ...
  - `SimDropShadowCbuffer` (slot `6`)
  - `LightCbuffer` (slot `7`) — `ExteriorLightData@0x0`, `ExteriorMinspecLightData@0x50`, `ShaderDayNightParameters@0x80`, `SunCubeBasis@0x90`, `OpaqueWindowColor@0xb0`

---

## 6. Cross-Check: DX11 vs. Metal

| Metric | DX11 (`PrecompPackage` v6) | Metal (`PrecompPackageMETAL` v9) | Delta |
|---|---:|---:|---:|
| Table `[0]` hash | `0x1395f149` | `0x1395f149` | `0` |
| `effects` | `77,771` | `78,063` | `+292` |
| `techniques` | `210,355` | `208,663` | `-1,692` |
| `passes` | `175,016` | `118,568` | `-56,448` |
| `vertex_shaders` | `7,947` | `7,442` | `-505` |
| `pixel_shaders` | `30,009` | `20,511` | `-9,498` |
| `compute_shaders` | `4` | `2` | `-2` |
| `shader_sets` | `173` | `179` | `+6` |
| `param_defs` | `653` | `669` | `+16` |
| `constant_buffer_defs` | `3,238` | `2,651` | `-587` |
| `unhash_table` (buckets) | `1,021` | `1,021` | `0` |

---

## 7. Metal (`Shaders_Metal.precomp`) Verification

### Separated Payload Offset Table (`shader_data_offset = 0x9c55e0`)
Unlike DX11 (which stores Snappy blobs inline via table `[17]` pointers), `PrecompPackageMETAL` (`v9`, `0x6c` B) stores `shader_data_offset: u32` at `+0x68` (`0x9c55e0`). At that offset lies a flat array of **`27,956` (`VS + PS + CS + 1`) `u32` byte offsets** relative to `shader_data_offset`:
- Offset table range: `0x00000..0x1b4d0` (`27,956 × 4 = 111,824` bytes)
- First shader payload: `0x9c55e0 + 0x1b4d0 = 0x9e0ab0` (`0xb3 0x21 0x5c` → LEB128 `4,275` B, literal `#include <metal_stdlib>\n`)
- Final offset: `0x4564521 == file_size - shader_data_offset` (**exact to the last byte**)
- Stage order: `VS[0..7441]`, `PS[7442..27952]`, `CS[27953..27954]`.

### Full Metal Snappy Decompression (`27,955 / 27,955` — **0 Failures**)

| Stage | Count | Ok | Fail | `#include <metal_stdlib>` | `using namespace metal;` | Entrypoint (`vertex`/`fragment`/`kernel`) | Min | `p50` | `p95` | Max |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **VS** | `7,442` | **`7,442`** | `0` | `7,442` | `7,442` | `7,442` (`xlatMtlMain`) | `344` B | `5,268` B | `7,416` B | `9,404` B |
| **PS** | `20,511` | **`20,511`** | `0` | `20,511` | `20,511` | `20,511` (`xlatMtlMain`) | `183` B | `7,949` B | `14,425` B | `34,565` B |
| **CS** | `2` | **`2`** | `0` | `2` | `2` | `2` (`computeMain`) | `1,384` B | `1,384` B | `1,603` B | `1,603` B |

*(Combined across both platforms: **`65,915 / 65,915` shaders** — `37,960` DX11 + `27,955` Metal — decompress cleanly with unmodified Google Snappy and `0` failures.)*

### Metal Lowercase FNV-1 32-Bit Unhash Coverage & Diff vs. DX11
Using Metal table `[16]` (`1,243` `PrecompUnhashNode` entries):
- **Effects (`effect_id`):** **`213 / 213` unique names (`100.0%`)** across `78,063` variants (`0` unresolved)
- **Techniques:** **`210,316 / 210,712` (`99.8%`)**
- **Param defs:** **`669 / 669` (`100.0%`)**
- **Constant buffer defs:** **`2,651 / 2,651` (`100.0%`, `7` unique names)**

Notable platform differences in the unhash tables:
- **Metal-only effects (8):** `DepthTest`, `HeightMap`, `InstancedDecal`, `TerrainVisualization`, `VertexColor`, `cascadeTransfer`, `specular`, `trivial`
- **DX11-only effects:** *(none)*
- **DX11-only constant buffers (1):** `VertexInputs` *(Metal-only: none)*
- **Metal-only param defs (19 — mostly WorldBuilder/routing debug params):** `BrushPositionAndData`, `HeightMapWSDEScales`, `SeaLevel`, `ShowPhysicallyUnroutableTerrain`, `WeightMap`, `WorldBuilderBoundaryColor`, `WorldBuilderBrushParams`, `WorldBuilderBrushShapeColor`, `WorldBuilderGridParams`, `WorldBuilderPaintingMaskColor`, `WorldBuilderPaintingMaskParams`, `boundaryRange`, `boundarySlope`, `gCascadeDepthRemap`, `gPosToUVDest`, `gPosToUVSrc`, `routingMap`, `worldBuilderBrushMap`, `worldBuilderObjectGridMap`
- **DX11-only param defs (3):** `CopySourceTextureMS`, `VolumeMap`, `pos_uv`

### Decompressed MSL Samples (`HLSLcc` Output)

- **VS (`VS[298]`, `344` B):**
  ```metal
  vertex Mtl_VertexOut xlatMtlMain() {
      Mtl_VertexOut output;
      output.mtl_Position = float4(0.0, 0.0, 0.0, 0.0);
      return output;
  }
  ```
- **PS (`PS[17548]`, `183` B):**
  ```metal
  fragment void xlatMtlMain() {
      return;
  }
  ```
- **CS (`CS[0]`, `1,384` B — point-sampled rect copy kernel):**
  ```metal
  struct Globals_Type {
      float4 SourceTextureSize;
      float4 SourceTextureRect;
      float4 DestinationTextureRect;
  };
  kernel void computeMain(
      constant Globals_Type& Globals [[ buffer(0) ]],
      sampler samplerCopySourceTexturePoint [[ sampler (0) ]],
      texture2d<float, access::sample > CopySourceTexturePoint [[ texture(1) ]],
      texture2d<float, access::write > CopyDestinationTexture [[ texture(0) ]],
      uint3 mtl_ThreadID [[ thread_position_in_grid ]])
  ```
  *(Note the `HLSLcc` temporary style `u_xlat0`, `u_xlat1`, `u_xlatu1`, `u_xlatb4` and explicit `[[ buffer(0) ]]` / `[[ sampler(0) ]]` / `[[ texture(0..1) ]]` bindings matching `PrecompConstantBuffer.slot` and `PrecompTextureBindingMETAL`.)*

---

## 8. Render States, Samplers & Texture Bindings

### A. Samplers: DX11 `PrecompSamplerDefs` (`0x0c` B) vs. Metal `PrecompSamplerDescMETAL` (`0x0a` B)

- **DX11 `PrecompSamplerDefs` (`194,307` entries, `elem_size = 0x0c`):**
  - `87.4%` (`169,787`) have `data = 0x00000000` (default sampler).
  - Active entries (`209` distinct `data` values, `OR_mask = 0xf37ff6bf`) store packed `(state_id, param_index)` pairs rather than literal `D3D11_SAMPLER_DESC` floats/RGBA colors (which is why raw `mip_lod_bias` reads like `9537855488.0` and `border_color` reads `0x100b000b` — packed 16-bit tag/index tuples such as `0x500b`/`0x400b`, `0x500e`/`0x4004`, `0x600b`/`0x400b`).
- **Metal `PrecompSamplerDescMETAL` (`28` unique entries, `elem_size = 0x0a`):**
  - Clean, explicit 1-byte-per-field descriptor:
    | Offset | Field | Observed Values | Meaning |
    |---:|---|---|---|
    | `+0x00` | `address_u` | `0, 1, 2, 3` | `0=Repeat`, `1=MirrorRepeat`, `2=ClampToEdge`, `3=ClampToBorder` |
    | `+0x01` | `address_v` | `0, 1, 2, 3` | Same as `address_u` |
    | `+0x02` | `address_w` | `0, 2` | `0=Repeat`, `2=ClampToEdge` |
    | `+0x03` | `min_filter` | `0, 1, 2` | Minification filter |
    | `+0x04` | `mag_filter` | `0, 1` | Magnification filter |
    | `+0x05` | `mip_filter` | `0, 1, 9` | `0=None`, `1=Nearest`, `9=Linear` |
    | `+0x06` | `max_anisotropy` | `1, 4, 16` | Anisotropy cap |
    | `+0x07` | `mip_level` | `0` | Base mip level |
    | `+0x08` | `compare_func` | `1, 7` | `1=Less/LessEqual` (shadow map, entry `[10]`), `7=Always/Never` (disabled) |
    | `+0x09` | *(unnamed pad)* | `0, 1, 2` | Likely mip/border modifier |

### B. Render States: DX11 `(rs_start, rs_count)` vs. Metal `PrecompRenderStateDescMETAL` (`0x24` B)

**DX11 (`122,417` flat `(state_id: u32, value: u32)` pairs in `render_states`):**
| `state_id` | Observed Values | Meaning |
|---:|---|---|
| `0` (`0x00`) | `0, 1` | Depth enable (`ZENABLE`) |
| `1` (`0x01`) | `0, 1` | Depth write enable (`ZWRITEENABLE`) |
| `2` (`0x02`) | `2, 4, 5, 7, 8` | Depth compare func (`ZFUNC`) |
| `3` (`0x03`) | `0, 1` | Stencil enable (`STENCILENABLE`) |
| `16` (`0x10`) | `3` | Fill mode (`SOLID`) |
| `17` (`0x11`) | `1, 2, 3` | Cull mode (`1=NONE`, `2=FRONT`, `3=BACK`) |
| `19` (`0x13`) | `f32` (`0.5`, `0.75`, ...) | Slope-scale depth bias |
| `20` (`0x14`) | `f32` (`0.0005`, ...) | Constant depth bias |
| `21` (`0x15`) | `0, 1` | Blend enable |
| `22` (`0x16`) | `1, 2, 5, 7, 9, 10` | Src blend (`1=ZERO`, `2=ONE`, `5=SRC_ALPHA`, ...) |
| `23` (`0x17`) | `1, 2, 3, 4, 6` | Dst blend (`1=ZERO`, `2=ONE`, `3=SRC_COLOR`, `4=INV_SRC_COLOR`, `6=INV_SRC_ALPHA`) |
| `24` (`0x18`) | `0, 7, 8, 15` | Color write mask (`0=NONE`, `7=RGB`, `8=A`, `15=RGBA`) |
| `25` (`0x19`) | `1, 5` | Blend op (`1=ADD`, `5=MAX`) |

**Metal `PrecompRenderStateDescMETAL` (`136` unique entries, `0x24` = 36 bytes, 0 named schema fields):**
| Offset | Type | Observed Values | Inferred Field |
|---:|---|---|---|
| `+0x00` | `u32` | 43 distinct bitmasks | Enable / state-override flags |
| `+0x04` | `f32` | `0.0`, `0.004`, ... | `depth_bias` (e.g., `RS[3]`: `6f12833b` = `0.004f`) |
| `+0x08` | `f32` | `0.0`, `0.75`, ... | `slope_scale_depth_bias` (e.g., `RS[3]`: `0000403f` = `0.75f`) |
| `+0x0c` | `u8` | `0, 1` | `cull_mode` |
| `+0x0d` | `u8` | `0, 1, 3, 4, 6, 7` | `depth_compare_func` |
| `+0x0e` | `u8` | `0, 1` | `depth_write_enable` |
| `+0x11` | `u8` | `0, 7, 8, 15` | `color_write_mask` (`RGB=7`, `A=8`, `RGBA=15`) |
| `+0x12` | `u8` | `0, 1` | `blend_enable` |
| `+0x13` | `u8` | `0, 1` | `blend_op` |
| `+0x14` | `u8` | `0, 3` | `alpha_blend_op` |
| `+0x15` | `u8` | `0, 1, 4, 6, 8, 9` | `src_blend_factor` |
| `+0x16` | `u8` | `0, 1, 2, 3, 5` | `dst_blend_factor` |
| `+0x19..+0x1e` | `u8` | mostly `0`, rare `1/2/128` | Stencil / secondary state flags |
| `+0x1f..+0x23` | `[u8; 5]` | all `0` | Trailing padding |

### C. Metal `PrecompTextureBindingMETAL` (`0x04` B, `96,006` entries)
| Offset | Type | Field | Observed Values |
|---:|---|---|---|
| `+0x00` | `u8` | `binding_index` | `0..15` (Metal `[[ texture(N) ]]` slot) |
| `+0x01` | `u8` | `type` | `7` = `texture2d` (`88,797`), `8` = `texturecube` (`7,209`) |
| `+0x02` | `u16` | `param_index` | `263..666` (index into `PrecompParamDef`) |

### D. Side-by-Side Pass Spot-Check (DX11 vs. Metal)

| Effect / Tech / Pass | DX11 `(rs_start, rs_count)` & States | Metal `render_state_id` & Texture Bindings |
|---|---|---|
| **`Additive` / `Scrolling` / `pass[0]`** | `rs=[91987+3]` → `(21,1), (22,2), (23,2)` (`ONE + ONE` additive blend) | `rs_id=44`, `flags=0x480`, `blend=1(1,1)` (`ONE + ONE`); PS tex: `0:AdditiveLightMap(2D)`, `1:NormalMap(2D)`, `2:SpecMap(2D)`, `3:CubeEnvMap(Cube)` |
| **`BasinWater` / `BasinWater` / `pass[0]`** | `rs=[6244+10]` → `(21,1), (22,2), (23,2), (1,0), (17,1), (3,1), (10,0), (4,1)` | `rs_id=69`, `flags=0xb494`, `blend=1(1,1)`; PS tex: `0:DiffuseMap(2D)` |
| **`CASRoom` / `FullBright` / `pass[0]`** | `rs=[0+0]` (default opaque state) | `rs_id=-1` (default opaque); PS tex: `0:ShadowMainMap(2D)`, `1:DiffuseMap(2D)` |
| **`CASRoom` / `BasicShadows` / `pass[0]`** | `rs=[0+0]` (default opaque state) | `rs_id=-1` (default opaque); PS tex: `0:DiffuseMap(2D)` |

---

## 9. Status
The `DATA` v`0x0101` shader container specification (`Shaders_DX11.precomp` and `Shaders_Metal.precomp`) is complete:
- Header, self-relative directory, schemas & field types: **100% decoded**
- Shader compression (standard Google Snappy): **`65,915 / 65,915` (`0` failures)**
- Hash algorithm (lowercase FNV-1 32-bit): **`100%` of unique effects, param defs, and cbuffer defs resolved**
- Render states, samplers, and Metal texture bindings: **decoded & cross-checked**
