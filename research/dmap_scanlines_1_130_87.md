# `DMAP` (`0xDB43E069`) `v5` / `v7` / `v9` Header & Scanline Spec (Patch `1.130.87`)

Read-only verification of all **`556`** `DMAP` (Deformer Map) resources across `ClientFullBuild0.package` (`250` `v5`) and `ClientDeltaBuild0.package` (`288` `v7`, `18` `v9`).

**Tool:** [inspect_dmap_scanlines.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_dmap_scanlines.py) (strictly read-only)
**Companion doc:** [deformers_dmap_bgeo_bond_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/deformers_dmap_bgeo_bond_1_130_87.md)

---

## 1. Exact Header Diff (`v5` vs. `v7` vs. `v9`, Little-Endian)

Earlier notes misread `+0x10` as a `u32 physique`; checking the smallest `39`-byte `v5` and `51`-byte `v7` entries byte-for-byte reveals the exact layout:

| Field | `v5` (`Full0`: `250`) | `v7` (`Delta0`: `288`) | `v9` (`Delta0`: `18`) |
|---|---|---|---|
| `version: u32` | `+0x00` (`5`) | `+0x00` (`7`) | `+0x00` (`9`) |
| `doubled_width: u32` | `+0x04` (`16`) | `+0x04` (`16`) | `+0x04` (`640`) |
| `height: u32` | `+0x08` (`16`) | `+0x08` (`16`) | `+0x08` (`640`) |
| `age_gender: u32` | `+0x0c` (`0x2078`) | `+0x0c` (`0x1078`) | `+0x0c` (`0x2078`) |
| **`species: u32`** | *(absent)* | **`+0x10` (`1` = Human)** | **`+0x10` (`1` = Human)** |
| `physique: u8`, `shape: u8`, `bones: u8` | `+0x10..+0x12` | `+0x14..+0x16` | `+0x14..+0x16` |
| `min_col, max_col, min_row, max_row` (`4×u32`) | `+0x16` | `+0x1a` | `+0x1a` |
| **Quantization Bounds (`f32`)** | *(fixed default)* | **`2×f32`** (`-0.75`, `+1.50`) | **`4×f32`** (`min_x, max_x, min_y, max_y`) |
| Empty-body EOF | **`39` B exact** (`I=0xa40d8ae98a405cb0`) | **`51` B exact** (`I=0x55ff8480c9fcb111`) | `data_len: u32` + RLE scanlines |

---

## 2. Scanline Table & RLE Body (`v9` Sample `I=0xa11bc331702bcd88`, `67,313` B)
- **Bounds (`4 × f32`):** `(-0.375, +0.75, -0.36, +0.72)`
- **Body header:** `data_len: u32 = 67,251` (`0x000106b3`), `width: u16 = 640` (`0x0280`), `flags: u16 = 1`, followed by the **row-start offset table** (`u16` ascending cumulative offsets: `0x0000, 0x0008, 0x0012, 0x001b, 0x0024, 0x002d, 0x0036, 0x003f, 0x0048, 0x0051, 0x0053, ...`)!
- Rows with identical consecutive offsets (`0x0053, 0x0053, 0x0053, ...`) represent empty/zero-delta scanlines skipped at zero cost.
- Each active scanline decodes RGB-style quantized `(dx, dy, dz)` vertex/normal deltas (neutral = `0x80`), mapped onto `GEOM` `UV1` coordinates (`u = 1.0 - u1` for mirrored right-side regions).
