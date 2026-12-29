# `LRLE` (`0x2BC04EDF`) `v0` & `V002` Format & Opcode Spec (Patch `1.130.87`)

Read-only census and opcode-stream verification across all **`4,714`** `LRLE` textures in `ClientDeltaBuild6–8.package` (`0` exist in `ClientDeltaBuild0` or `ClientFullBuild0–8`).

**Tool:** [inspect_lrle_v002.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_lrle_v002.py) (strictly read-only)
**Companion doc:** [cas_geom_lrle_morphs_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/cas_geom_lrle_morphs_1_130_87.md)

---

## 1. Full Census (`ClientDeltaBuild6–8.package`, `4,714` Entries)

| Metric | `LRLE` `v0` (`0x00000000`) | `LRLE` `V002` (`0x32303056` = `"V002"`) |
|---|---:|---:|
| **Count** | **`1,821`** (`38.6%`) | **`2,893`** (`61.4%`) |
| **Dimensions** | `1024×2048` (`100%`) | `1024×2048` (`100%`) |
| **Mip Count** | `9` (`1024×2048` → `4×8`, `100%`) | `9` (`1024×2048` → `4×8`, `100%`) |
| **File Size (min / p50 / max)** | `77` / `12,815` / `558,815` B | `338` / `28,424` / `2,515,918` B |
| **Palette Entries (min / p50 / max)** | *(none — inline)* | **`32` / `1,524` / `55,904`** `u32` BGRA |

---

## 2. Exact Header & Layout Diff (`v0` vs. `V002`)

```c
struct LrleHeader {
    char     magic[4];           // +0x00: "LRLE"
    uint32_t version;            // +0x04: 0x00000000 (v0) or 0x32303056 ("V002")
    uint16_t width;              // +0x08: 1024
    uint16_t height;             // +0x0a: 2048
    uint32_t mip_count;          // +0x0c: 9
    uint32_t mip_offsets[mips];  // +0x10: relative to data_start
};
```
- **`v0`:** `data_start = 16 + mip_count × 4` (`52` for 9 mips). Pure LEB128 byte-length stream (verified **`135 / 135`** small all-transparent entries exact: `1024×2048×4 = 8,388,608` = `80 80 80 04`, `4×8×4 = 128` = `80 01`).
- **`V002`:** Inserts a **global BGRA palette table** immediately after `mip_offsets`:
  - `palette_count: u32` at `16 + mip_count × 4` (`@52`)
  - `palette: u32[palette_count]` (little-endian `0xAARRGGBB` / `BGRA` bytes)
  - **`data_start = 16 + mip_count × 4 + 4 + palette_count × 4`**
  - Verified exact EOF on smallest sample `I=0xc0482e825d1e1d4b` (`pal=99`, `data_start=452`, `offs[8]=425`, `mip[8]=3 B: 82 02 61` → `452 + 425 + 3 = 880 B` **exact EOF**!).

---

## 3. Exact `V002` LEB128 Opcode Table — **100.00% Verified (`116,779,625` Tokens!)**

Each command starts with an unsigned **LEB128** varint `tok`. **Across all `2,893` `V002` textures (`26,037` mips), *only 3 operations exist* (`op3` values `0, 3, 6, 7` occur `0` times!):**

| Opcode | Count | Operand(s) | Total Tokens | Share |
|---|---|---|---:|---:|
| **`op3 == 2` (`0b010`)** — Solid Repeat (`u8`) | `tok >> 3` | **`1` B** `u8` palette index | **`68,561,234`** | **`58.71%`** |
| **`op2 == 1` (`op3 ∈ {1, 5}`)** — Literal Run | `tok >> 2` | **`count` × `LEB128`** palette indices | **`42,858,229`** | **`36.70%`** |
| **`op3 == 4` (`0b100`)** — Solid Repeat (`u16 LE`) | `tok >> 3` | **`2` B** `u16 LE` palette index | **`5,360,162`** | **`4.59%`** |
| `op3 ∈ {0, 3, 6, 7}` | — | *(never emitted in patch `1.130.87`)* | **`0`** | **`0.00%`** |

### Final Verification Result (`ClientDeltaBuild6–8.package`)
- **Full 9-mip textures exact:** **`2,893 / 2,893` (`100.00%`)**
- **Individual mip streams exact (`pix == w × h` AND `pos == mip_len`):** **`26,037 / 26,037` (`100.00%`)**
- **Root cause of earlier `mip[1..4]` errors:** `op3 == 4` (`0b100`) is **solid palette repeat with a 2-byte `u16 LE` palette index** (e.g., `1c 3e 01` → `3` px of `palette[0x013e = 318]`), NOT a skip/transparent run! That single fix eliminated all `op3 == 0/3/6/7` false positives and hit **`100.00%`**.

---

## 4. Clean-Room Implementation (`opents4-core::lrle`)
```rust
while pos < stream.len() {
    let tok = read_leb128(stream, &mut pos);
    match tok & 0x07 {
        2 => { // solid repeat, 1-byte palette index
            let cnt = tok >> 3;
            let px = palette[stream[pos] as usize]; pos += 1;
            out.extend(std::iter::repeat(px).take(cnt));
        }
        4 => { // solid repeat, u16 LE palette index
            let cnt = tok >> 3;
            let idx = u16::from_le_bytes([stream[pos], stream[pos + 1]]) as usize; pos += 2;
            let px = palette[idx];
            out.extend(std::iter::repeat(px).take(cnt));
        }
        1 | 5 => { // literal run of LEB128 palette indices
            let cnt = tok >> 2;
            for _ in 0..cnt {
                let idx = read_leb128(stream, &mut pos);
                out.push(palette[idx]);
            }
        }
        other => return Err(LrleError::UnknownOpcode(other)),
    }
}
```
- **Test vectors:**
  - `v0` all-transparent: `ClientDeltaBuild6` `I=0x9c580586559b5849` (`77` B, `1024×2048`, `9` mips)
  - `V002` small (`pal=99`): `ClientDeltaBuild6` `I=0xc0482e825d1e1d4b` (`880` B, `mip[8] = 82 02 61`)
  - `V002` large-palette (`pal=477`): `ClientDeltaBuild6` `I=0xb1f55f4e46028602` (`9/9` mips exact!)
