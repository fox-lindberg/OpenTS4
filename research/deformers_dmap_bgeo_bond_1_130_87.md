# CAS Deformer Payloads: `DMAP`, `BGEO`, `BOND` & `SMOD` (Patch `1.130.87`)

Read-only binary specification and EOF verification of all four CAS deformer formats across `ClientFullBuild0.package` and `ClientDeltaBuild0.package`.

**Tool:** [inspect_deformers.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_deformers.py) (strictly read-only)
**Companion doc:** [cas_geom_lrle_morphs_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/cas_geom_lrle_morphs_1_130_87.md) (`GEOM` `v12`/`v15` `UV1` + vertex IDs)

---

## 1. Census & Exact EOF Verification

| Format | Type ID | `Full0` Count | `Delta0` Count | Chunk / File Version | Size (min / p50 / max, `Delta0`) | EOF Verified |
|---|---|---:|---:|---|---|---|
| **`BOND`** | `0x0355E0A6` | `103` | `267` | RCOL v3 / chunk **`v1`** | `96 / 668 / 2,384` B | **`370 / 370` (`100.0%`)** |
| **`BGEO`** | `0x067CAA11` | `537` | `1,046` | RCOL v3 / **`"BGEO"` `v0x0600` (`1536`)** | `7,888 / 21,226 / 39,306` B | **`400 / 400` (`100.0%`)** |
| **`SMOD`** | `0xC5F6763E` | `276` | `683` | RCOL v3 / chunk **`v144` (`0x90`)** | `72` B chunk | **`563 / 683`** link to `BGEO` |
| **`DMAP`** | `0xDB43E069` | `250` (`v5`) | `306` (`288` `v7`, `18` `v9`) | Raw LE **`v5` / `v7` / `v9`** | `51 / 49,030 / 2,813,079` B | Header & body mapped |

---

## 2. Exact Binary Layouts

### 2.1 `BOND` (`0x0355E0A6`) — Bone Delta (`100%` Exact `8 + N × 44`)
Wrapped in RCOL v3 (`pub=1, ext=0, icnt=1`, chunk `@0x2c`):
```c
struct BondChunk {
    uint32_t version;        // +0x00: 1 (370/370)
    uint32_t count;          // +0x04: N bone adjustments
    struct {
        uint32_t bone_hash;  // +0x00: lowercase FNV-1 32-bit (matches RIG 3.1)
        float pos[3];        // +0x04: translation delta (x, y, z)
        float scale[3];      // +0x10: scale delta/multiplier (x, y, z)
        float quat[4];       // +0x1c: rotation quaternion (x, y, z, w)
    } entries[N];            // 44 B each
};
```
- Verified **`8 + count × 44 == chunk_size`** on **`103 / 103`** (`Full0`) and **`267 / 267`** (`Delta0`).

### 2.2 `BGEO` (`0x067CAA11`) — Blend Geometry (`100%` Exact `20 + L×12 + I×2 + V×6`)
Wrapped in RCOL v3 (`pub=1, ext=0, icnt=1`, chunk `@0x2c`):
```c
struct BgeoChunk {
    char     tag[4];         // +0x00: "BGEO"
    uint32_t version;        // +0x04: 0x0600 (1536, 400/400)
    uint32_t lod_count;      // +0x08: L (typically 4)
    uint32_t index_count;    // +0x0c: I (number of vertex-ID delta entries)
    uint32_t vector_count;   // +0x10: V (number of quantized 3×i16 delta vectors)
    struct {
        uint32_t base_vert;
        uint32_t num_verts;
        uint32_t num_deltas;
    } lods[L];               // 12 B each (NOT 16 B!)
    uint16_t indices[I];     // 2 B each
    int16_t  vectors[V][3];  // 6 B each (quantized dx, dy, dz)
};
```
- Verified exact byte-for-byte EOF:
  - `Full0` `I=0x6b7c8ffafd09161d`: `20 + 4×12 + 3,679×2 + 1,389×6 = 15,760` B **`== chunk_size`**
  - `Delta0` `I=0x4d8c7df52a4076d0`: `20 + 4×12 + 2,824×2 + 5,572×6 = 39,148` B **`== chunk_size`**

### 2.3 `DMAP` (`0xDB43E069`) — Deformer Map (`v5` / `v7` / `v9`)
Raw little-endian binary (NOT RCOL):
- `+0x00`: `version: u32` (`5` in `Full0`; `7` or `9` in `Delta0`)
- `+0x04`: `width: u32` (`640`, `160`, `1280`)
- `+0x08`: `height: u32` (`640`, `160`)
- `+0x0c`: `age_gender: u32` (`0x2078` adult male/female, `0x1078` single-gender)
- `+0x10`: `physique: u32` (`1` / `265`)
- **Version delta (`v5` → `v7` → `v9`):**
  - `v5`: `is_shape: u8`, `has_bones: u8`, then `min_r / max_r / min_c / max_c` + RLE scanline body (`body @ +38`)
  - `v7+`: inserts **`region: u32`** at `+0x14` (e.g., `9`), shifting `is_shape`, `has_bones`, and bbox to **`body @ +42`**
  - `v9`: stores float min/max bounds ahead of the RLE scanline stream (e.g., `1280×640`, `shape=2`, `I=0x7a9d44ab67d00802`)
- Body stores row-oriented RLE-compressed RGB-style `(dx, dy, dz)` position or normal deltas indexed by `GEOM` **`UV1`**, with `0x80` = zero-delta neutral bias.

### 2.4 `SMOD` (`0xC5F6763E`) — Sim Modifier (`chunk_v = 144`, `72` B)
RCOL v3 container (`pub=1, ext=1, icnt=1`) linking a CAS slider/preset directly to its **`BGEO`** (`ext[0]` type `0x067CAA11`, **`563 / 683`** verified in `Delta0`).

---

## 3. End-to-End Deformer Walk-Throughs
1. **Body / Slider Morph (`DMAP` `v7`):** `I=0x211072a6790ae103` (`400` B, `160×160`, `ag=0x2078`, `phys=1`, `reg=9`, `shape=0`, `body@42`).
2. **Head / Facial Preset (`SMOD` → `BGEO` + `BOND`):**
   - `SMOD` `I=0xedff1d39c1e4139b` (`v144`, `72` B chunk)
   - → **`BGEO`** `I=0x8c7a63c872ed44dc` (verified in `Delta0`, `v0x0600`)
   - + paired **`BOND`** `I=0xedff1d39c1e4139b` (`v1`, `624` B chunk, `14` bone adjustments; `adj[0]`: `bone_hash=0xac76272c`, `pos=(0.0, 0.0239, 0.0)`).
3. **Standalone `BOND` (`Full0`):** `I=0x92e25a9c47598763` (`v1`, `2,340` B chunk, **`53`** bone adjustments; `adj[0]`: `bone_hash=0x4f8a24be`, `pos=(0.1070, -0.0208, -0.0460)`, `scale=(1,1,1)`, `quat=(0,0,0,1)`).

---

## 4. Clean-Room Application Math for `OpenTS4-RS`
1. **`BOND`:** For each `bone_hash`, compose `T += w * pos`, `S *= (1 + w * (scale - 1))`, `Q = slerp(Q, Q * quat, w)` onto the `RIG 3.1` rest pose before skinning.
2. **`BGEO`:** For the active `LOD`, index `indices[]` by `GEOM` `VertexID`, accumulate quantized `int16` `(dx, dy, dz)` position & normal deltas scaled by morph weight `w`.
3. **`DMAP`:** Sample `(u1, v1)` from `GEOM` `UV1` into the decoded `(w, h)` delta map (bias `0x80` = `0.0`); apply mirrored `u = 1 - u1` when evaluating right-side/mirrored regions.
