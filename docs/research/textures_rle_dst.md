# Textures: `RLE2`, `RLES`, `LRLE` & `DST1`/`DST5`

Public community findings from `s4ptacle/Sims4Tools` (`s4pi.ImageResource`), `blancodagoat/blender-sims4-geom`, and `thesims4moddersreference.org`.

## Resource Types
- **`DST` / `DDS` (`0x00B2D882`)** — Used for object diffuse textures, UI sprite atlases (`UI.package`), and standard textures.
  - OpenTS4 already decodes `DST1`, `DST5` (4-plane order: `[alpha_ep: N*2] [color_ep: N*4] [alpha_idx: N*6] [color_idx: N*4]`), `ATI2`, and RGBA (`src/assets/dds.cpp`).
- **`RLE2` (`0x3453CF95`)** — Primary compressed **diffuse/color** format for CAS items (clothing, hair, skin overlays, accessories).
  - Run-length-encoded block-compressed (DXT5 / BC3) variant.
  - *Why our Sim `CASP` parts didn't have color yet:* CAS diffuse textures are stored primarily as **`RLE2` (`0x3453CF95`)**, not `DDS` (`0x00B2D882`)!
- **`RLES` (`0xBA856C78`)** — CAS **specular / detail** maps.
  - Multi-channel lighting layout:
    - `R`: cube map blur / glossiness
    - `G`: cube map strength
    - `B`: falloff / enamel shine
    - `A` / mask: application zone / intensity
- **`LRLE` (`0x2BC04EDF`)** — Lossless / minimally compressed high-detail diffuse format introduced for **skin tones** and color-slider assets.

## Primary References
- `https://github.com/s4ptacle/Sims4Tools` (`s4pi.ImageResource` for `RLE2`, `RLES`, `LRLE` encoding/decoding)
- `https://github.com/blancodagoat/blender-sims4-geom` (clean pure-Python `RLE` decompression implementation)
