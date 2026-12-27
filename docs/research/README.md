# OpenTS4 Public Format Research & Reference Index

This folder collects **publicly documented, community reverse-engineered *The Sims 4* file format specifications and open-source tool references** used to guide OpenTS4's clean-room C++20 implementation. Zero EA/Maxis proprietary code or assets are stored here.

## Documents in This Folder
- [textures_rle_dst.md](textures_rle_dst.md) — `RLE2`, `RLES`, `LRLE`, `DST1`/`DST5`, and channel packing
- [cas_and_meshes.md](cas_and_meshes.md) — `CASP`, `CompositionMethod`, `TONE`, `GEOM`, `MODL`/`MLOD`, `MATD`/`MTST`/`UVScales`
- [animation_and_rigs.md](animation_and_rigs.md) — `RIG`, `CLIP` / `S3CLIP`, 12-bit quaternion quantization
- [ui_scaleform_gfx.md](ui_scaleform_gfx.md) — `UI.package`, Scaleform `GFX` v15, `DefineExternalImage2`, `DefineSubImage`, `DoABC2`
- [lot_architecture_and_audio.md](lot_architecture_and_audio.md) — `LDNB v3`, `.blueprint`/`.bpi`, Build Mode resource types, `SNR`/`SNS`/`AUDT`/`EALayer3`
- [maxis_official_talks.md](maxis_official_talks.md) — Official EA/Maxis GDC talks (SmartSim, Posture Graph, Concurrent Interactions, Lighting/Rooms)
- [community_docs_and_repos.md](community_docs_and_repos.md) — EA 2014 CC Guide, `TDESC`, `Llama-Logic/Binary-Templates`, `s4tk`, `TS4-Unbox`, `how-the-sims-4-works`, `PRECOMP` shaders

## Master Resource Type ID Table (Verified + Community)

| Resource | Type ID | Role | OpenTS4 Status |
| :--- | :--- | :--- | :--- |
| `DBPF` | (container) | `.package` / `.save` archive | Done (`src/assets/dbpf.cpp`, `dbpf_writer.cpp`) |
| `DDS` / `DST` | `0x00B2D882` | Diffuse/UI textures (`DST1`/`DST5`/`ATI2`) | Done (`src/assets/dds.cpp`) |
| `RLE2` | `0x3453CF95` | CAS diffuse/shadow textures | Planned (next for Sim textures!) |
| `RLES` | `0xBA856C78` | CAS specular/detail maps | Planned |
| `LRLE` | `0x2BC04EDF` | Lossless/high-detail skin & slider maps | Planned |
| `STBL` | `0x220557DA` | Localized strings (`58,467` in `ENG_US`) | Done (`src/assets/stbl.cpp`) |
| `OBJD` | `0xC0DB5AE7` | Object definitions (`PropertyStream` v2) | Done (`src/assets/objd_index.cpp`) |
| `MODL` | `0x01D10F34` | Object 3D model container (`RCOL`) | Done (`src/assets/mesh_rcol.cpp`) |
| `MLOD` | `0x01661233` | Object LOD mesh group table (`RCOL`) | Done (`src/assets/mesh_rcol.cpp`) |
| `RSLT` / Slot | `0xD3044521` | Object routing/containment slots | Indexed (`objd_index.cpp`) |
| `FTPT` | `0xD382BF57` | Object placement footprint | Referenced in `OBJD` |
| `CASP` | `0x034AEECB` | Create-A-Sim part metadata | Done (`src/assets/casp.cpp`, `91%` GEOM hit) |
| `GEOM` | `0x015A1849` | CAS body/hair/clothing meshes | Done (`src/assets/geom.cpp`, `50/50`) |
| `RIG` | `0x8EAF13DE` | Skeleton bone hierarchy | Done (`src/assets/rig.cpp`) |
| `CLIP` | `0x6B20C4F3` | `S3CLIP` animation curves | Header done (`src/assets/clip.cpp`) |
| `GFX` | `0x62ECC59A` | Scaleform GFx v15 UI movies (`258` in `UI.package`) | Parsed (`src/gfx/gfx_movie.cpp`, `abc_parser.cpp`) |
| `Block` / Room | `0x07936CE0` | Enclosed room / wall bounds | Researching (`LDNB v3`) |
| `Floor` | `0xB4F762C9` | Floor tile placement & textures | Researching (`LDNB v3`) |
| `Foundation` | `0x2FAE983E` | Foundation elevation & styles | Researching (`LDNB v3`) |
| `MaterialDef` | `0x01D0E75D` | Wall/floor material definitions | Researching |

## Key Open-Source Community Repositories
- **`s4ptacle/Sims4Tools`** — Active continuation of `s4pi` / `s4pe` (`.package`, `CASP`, `TONE`, `RLE2`/`RLES`/`LRLE`, `DST`)
  - https://github.com/s4ptacle/Sims4Tools
- **`Llama-Logic/Binary-Templates`** — 010 Editor `.bt` templates for `CASP`, `GEOM`, `CLIP`, `STBL`, `RSLT` (`0xD3044521`)
  - (Search `Llama-Logic Binary-Templates` on GitHub)
- **`blancodagoat/blender-sims4-geom`** — Pure-Python `GEOM` + `RLE2`/`RLES` decompression reference
  - https://github.com/blancodagoat/blender-sims4-geom
- **`Demeterio/TS4-Animation-Browser`** — Desktop browser/previewer for TS4 `CLIP` animations & rigs
  - https://github.com/Demeterio/TS4-Animation-Browser
- **`vgmstream/vgmstream`** — `src/meta/ea_eaac.c` & `EALayer3` decoder for `.snr`/`.sns`
  - https://github.com/vgmstream/vgmstream
- **`ealayer3`** — Reference decoder for EA Layer 3 audio streams (`.snr` / `.sns` → WAV/MP3)
- **`thesims4moddersreference.org`** — Community resource type & modding reference
