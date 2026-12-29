# OpenTS4-RS Research Index — The Sims 4 Patch `1.130.87`

Master index for all **`33`** strictly read-only format specs, binary analyses, and live-capture reports covering **The Sims 4 Patch `1.130.87`** (macOS `1.130.87.1220` / Windows Steam `1.130.87.1020`).

> **Phase status:** Research phase **COMPLETE**. Zero game files or user saves were modified.

---

## Deferred / On-Demand Items *(NOT blockers to `OpenTS4` bring-up)*

| # | Item | Current Status |
|---:|---|---|
| `1` | Live `ARB` (`op_type: 34`) raw `arb_data` hex sample | Pipeline traced end-to-end; 2-line hook ready in [arb_op34_payload_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/arb_op34_payload_1_130_87.md#L45-L52) |
| `2` | `16` compile-time-hashed `LDNB` v3 ASCII section names | All `34 / 34` offsets, sizes, strides & `Simulation.dylib` reader/writer clusters mapped; `18 / 34` unhashed in [ldnb_v3_sections_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/ldnb_v3_sections_1_130_87.md) |
| `3` | Runtime `DefineFont3` / glyph wrapper for `Sims4 Symbols` (`font_id=7`, `13,866` B) | All `9 / 9` `DefineCompactedFont` tags isolated in `I=0x5c7cb2846f0fca7a`; `8 / 9` TTF-substitutable in [scaleform_gfx_ui_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/scaleform_gfx_ui_1_130_87.md#L64-L82) |

---

## Table of Contents

### 1. Archives, Resources, Tuning & Core Containers
| Research Doc | Inspector Script | Key Coverage |
|---|---|---|
| [dbpf_and_resourceman.md](file:///Users/kyle/OpenTS4-RS/research/dbpf_and_resourceman.md) | [inspect_dbpf.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_dbpf.py) | DBPF 2.1, `0xFFE0` tombstones, `Resource.cfg` / `Delta/` priority stack, `_resourceman` (`15` methods) |
| [dbpf_payload_formats.md](file:///Users/kyle/OpenTS4-RS/research/dbpf_payload_formats.md) | [inspect_simdata.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_simdata.py) | `SIMDATA` (`DATA` `v0x0100`/`0x0101`), `STBL` v5, `Areas/*.world` overview |
| [combined_tuning_format.md](file:///Users/kyle/OpenTS4-RS/research/combined_tuning_format.md) | [inspect_combined_tuning.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_combined_tuning.py) | `COMBINED_TUNING` (`0x62E94D38`): XML → binary `PackedXmlDocument` (`47,198` `<I>`) |
| [save_and_tray_formats.md](file:///Users/kyle/OpenTS4-RS/research/save_and_tray_formats.md) | [inspect_save_payloads.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_save_payloads.py) | `.save` DBPF (`SaveGameData`, `396` `ZoneObjectData`, `3` JFIF/`ALFA` thumbnails) & `Tray/` + `LotTemplate_pb2` |
| [hidden_gems_and_gaps_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/hidden_gems_and_gaps_1_130_87.md) | [inspect_hidden_gems.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_hidden_gems.py) | `121` undocumented DBPF types (`LITE`, `AUEV`, `DXT5RLES`, `WRPR`), `91` `sims4/gsi/*`, platform extras |

### 2. Native Binaries, Simulation Boundary & Live Wire Captures
| Research Doc | Inspector Script | Key Coverage |
|---|---|---|
| [client_host_executables.md](file:///Users/kyle/OpenTS4-RS/research/client_host_executables.md) | — | `TS4_x64.exe` vs. macOS `The Sims 4` (`3,901` `EA::Sims4::*` + `1,407` `Scaleform::*` RTTI) |
| [simulation_native_modules.md](file:///Users/kyle/OpenTS4-RS/research/simulation_native_modules.md) | [inspect_simulation_dll.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_simulation_dll.py) | `6` host C ABI exports + all `41 / 41` `PyModuleDef` tables (`_cmsg`/`_routing` absent) |
| [native_module_signatures_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/native_module_signatures_1_130_87.md) | [inspect_native_signatures.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_native_signatures.py) | `225` methods / `696` call sites across Big 5 (`_buildbuy`, `_pathing`, `_cas`, `_zone`, `_placement`) |
| [cython_extensions.md](file:///Users/kyle/OpenTS4-RS/research/cython_extensions.md) | [inspect_cython_exts.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_cython_exts.py) | `4` Cython `0.29.21` extensions + pure-Python `.pyc` fallbacks |
| [wire_boundary_protos.md](file:///Users/kyle/OpenTS4-RS/research/wire_boundary_protos.md) | [inspect_wire_boundary.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_wire_boundary.py) | `_omega` / `_areaops` + all `57 / 57` `generated.zip` protobufs (`1,432` msgs) |
| [live_probe_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/live_probe_1_130_87.md) | `ts4_probe/` | Live Python 3.7 introspection (`114 / 116` native modules loaded) |
| [live_op_stats_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/live_op_stats_1_130_87.md) | `ts4_probe/probe_op_stats.py` | Cross-platform macOS vs. Windows `ViewUpdate` outbound op stats |
| [inbound_and_mode_ops_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/inbound_and_mode_ops_1_130_87.md) | `ts4_probe/probe_inbound_ops.py` | Inbound `Client → Sim` calls + `live`/`buildbuy`/`cas` stats (`140 / 444` union!) |
| [ghidra_simulation_deep_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/ghidra_simulation_deep_1_130_87.md) | — | `2,481` `EA::Sims4::*` + `318` `Sims3::Animation::*` RTTI, `BNDL`/`LDNB`, `omega::` stack |
| [buildbuy_pathplanner_snr_edge_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/buildbuy_pathplanner_snr_edge_1_130_87.md) | — | `Lot2DArray`/`Lot3DArray`, `SeLct` navmesh, `SNR` looped `0x20` flag (`997 / 997`!) |

### 3. Objects, Lots & Worlds
| Research Doc | Inspector Script | Key Coverage |
|---|---|---|
| [objd_objc_rslt_formats.md](file:///Users/kyle/OpenTS4-RS/research/objd_objc_rslt_formats.md) | [inspect_objd_rslt.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_objd_rslt.py) | `OBJD` (`v2`), `OBJC` (`v24`→`v26`), `RSLT` (`v10`, `18/19` bones verified) + 3-object chain |
| [ldnb_v3_format_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/ldnb_v3_format_1_130_87.md) | — | Recovered `BNDL`/`LDNB` v3 C struct, validator (`0xb9ea1f`), 24-bit BE footer |
| [ldnb_v3_sections_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/ldnb_v3_sections_1_130_87.md) | — | All `34 / 34` keyed sections (`18` unhashed incl. `WallPatternLayer`, inner structs, clusters) |
| [world_internals_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/world_internals_1_130_87.md) | [inspect_world_internals.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_world_internals.py) | `18` base `.world` archives (`0xAE39399F`, `0x033B2B66`, `WCLR`, `0x9063660E`, `0xE0ED7129`, `0xBC80ED59`) |

### 4. Geometry, CAS, Textures & Deformers
| Research Doc | Inspector Script | Key Coverage |
|---|---|---|
| [geometry_cas_textures.md](file:///Users/kyle/OpenTS4-RS/research/geometry_cas_textures.md) | — | `MODL`, `MLOD`, `CASP` (`v52`), `RLE2` (`174,765` DXT5 blocks verified), `LRLE` overview |
| [cas_geom_lrle_morphs_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/cas_geom_lrle_morphs_1_130_87.md) | [inspect_cas_geom_morphs.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_cas_geom_morphs.py) | `GEOM` (`v12`→`v15`), `LRLE` (`v0`/`V002`), `CASP` v52 `<QII` end-to-end chain |
| [lrle_v002_opcodes_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/lrle_v002_opcodes_1_130_87.md) | [inspect_lrle_v002.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_lrle_v002.py) | **`2,893 / 2,893` (`100.00%`)** `V002` textures & `26,037 / 26,037` mips pixel-exact (`116.8M` tokens) |
| [deformers_dmap_bgeo_bond_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/deformers_dmap_bgeo_bond_1_130_87.md) | [inspect_deformers.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_deformers.py) | `BOND` (`370/370`), `BGEO` (`400/400`, `12` B LODs), `SMOD` (`v144`), `DMAP` overview |
| [dmap_scanlines_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/dmap_scanlines_1_130_87.md) | [inspect_dmap_scanlines.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_dmap_scanlines.py) | `DMAP` `v5`/`v7`/`v9` exact headers, quantization bounds & `v9` `u16` row-offset table |

### 5. Animation (`RIG`, `CLIP`, `JAZZ`, `ARB`)
| Research Doc | Inspector Script | Key Coverage |
|---|---|---|
| [anim_rig_ftpt_formats.md](file:///Users/kyle/OpenTS4-RS/research/anim_rig_ftpt_formats.md) | [inspect_anim_formats.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_anim_formats.py) | `RIG` v3.1 (`23,407/23,407` FNV-1), `CLIP`, `ClipHeader`, `FTPT`, `RSLT` |
| [animation_arb_jazz_clip_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/animation_arb_jazz_clip_1_130_87.md) | [inspect_animation.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_animation.py) | `JAZZ` (`<?xml`→`DATA v0x0101`), `CLIP` `v18` (`300/300` `_pilC3S_` v2), `ARB` volume |
| [arb_op34_payload_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/arb_op34_payload_1_130_87.md) | — | `Animation_pb2.AnimationRequestBlock` → `Sims3::Animation` pipeline + live hook snippet |

### 6. Rendering, Shaders, Configs, Audio & Scaleform UI
| Research Doc | Inspector Script | Key Coverage |
|---|---|---|
| [precomp_data_format.md](file:///Users/kyle/OpenTS4-RS/research/precomp_data_format.md) | [inspect_precomp.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_precomp.py) | `DATA` v`0x0101` DX11 + Metal shaders (`65,915 / 65,915` Snappy), render states, samplers |
| [configs_legacy_and_gfx_ui.md](file:///Users/kyle/OpenTS4-RS/research/configs_legacy_and_gfx_ui.md) | — | `GraphicsRules.sgr`, `GraphicsCards.sgr`, `Shaders_Win32.precomp`, `Metal.metallib` |
| [client_renderer_shaders_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/client_renderer_shaders_1_130_87.md) | — | `345` renderer RTTI, `6` core cbuffers, 4-pass SDL3 GPU / `wgpu` architecture |
| [audio_pipeline.md](file:///Users/kyle/OpenTS4-RS/research/audio_pipeline.md) | [inspect_audio.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_audio.py) · [inspect_audio_deep.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_audio_deep.py) | `SNR` (`100%` `0x05` EALayer3 v2, `997/997` EOF), `SNS` (`203`), `AUDT` (`v1`/`v3`/`v4`/`v6`), `Audio_pb2` |
| [scaleform_gfx_v15_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/scaleform_gfx_v15_1_130_87.md) | [inspect_scaleform_gfx.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_scaleform_gfx.py) | `258` `GFX` (`v14`/`v15`/`v17`), tags, `DefineExternalImage2`, `5` named panels |
| [scaleform_gfx_ui_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/scaleform_gfx_ui_1_130_87.md) | [inspect_gfx_ui.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_gfx_ui.py) | Ruffle shim audit: `4` tags, `504` `olympus.*`, `77` `scaleform.*`, `9/9` compacted fonts |
