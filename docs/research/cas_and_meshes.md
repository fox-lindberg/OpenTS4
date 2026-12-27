# CAS Parts, Meshes & Material Parameters

## `CASP` (`0x034AEECB`) & Skin Tone Compositing
- Trailing TGI table order (verified on `ClientFullBuild0.package`): `(u64 instance, u32 group, u32 type)` — gave `91/100` `CASP → GEOM` hit rate and `50/50` `GEOM` v12 decodes.
- **`CompositionMethod`** controls how a CASP overlay/makeup texture blends over the base skin (`TONE`):
  - `0`: render raw with no base-skin blending (used for vivid makeup).
  - `3`: blend smoothly into default/custom skin tones (skin details, overlays).
  - `4`: specialized edge blending near hairlines, eyebrows, and borders.
- **`TONE`** resources supply base skin color ramps & swatch definitions.

## `GEOM` (`0x015A1849`)
- Body, hair, clothing, and accessory meshes.
- Vertex attributes: `Position` (Float3), `Normal` (Float3), `UV` (Float2), `BoneAssignment` (UByte4), `BoneWeights` (UByte4N).
- Face index header (verified on `50/50` real `GEOM`s): `u32 num_face_point_lists`, `u8 bytes_per_index` (`2` or `4`), `u32 num_face_points`.

## `MODL` (`0x01D10F34`) / `MLOD` (`0x01661233`)
- Verified on real `counterIsleModGF_01_noir01` (`MODL=211 tex=203 miss=0` on `'Connor'`):
  - Shared-`VBUF` group fields: `+0x18 = stream_offset` (bytes), `+0x20 = start_index`, `+0x24 = min_vertex_index`, `+0x28 = vertex_count`, `+0x2C = prim_count`.
- `OBJD` (`0xC0DB5AE7`) `PropertyStream` v2 stores `ResourceKey` as **`(u32 inst_hi, u32 inst_lo, u32 type, u32 group)`**.
- `0x8D20ACC6` points to the object's `MLOD`/`MODL` instance ID.

## `MTST`, `MATD` & `UVScales`
- **`MTST`**: bridges a mesh group subset to material state / swatch `MATD` chunks.
- **`MATD`**: shader hash + parameters block (`DiffuseMap`, `SpecularMap`, `NormalMap`, `AlphaThreshold`, `UVScale`/`UVScales` as `Float2`/`Float4` tiling factors, Fresnel/refraction for glass/water).
