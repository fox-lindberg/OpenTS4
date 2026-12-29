# `BNDL` / `LDNB` v3 Bundle Container Specification (Patch `1.130.87`)

Strictly read-only reverse-engineering specification recovered from the `x86_64` slice of macOS `Simulation.dylib` (`fat_offset = 0x4000`) and verified byte-for-byte against *Streamlet Single*'s real `104,853`-byte `architecture_data` blob inside `Slot_00001112.save`.

> **Tooling note:** Targeted `x86_64` disassembly (`/usr/bin/objdump`) was used after canceling a slow piped Ghidra 12.2 headless run; all temporary `/tmp/` slices and scripts were deleted afterward.

---

## 1. Key Structural Insight: `LDNB` Is a Generic Key-Value Bundle (`BNDL`)

`LDNB` (`0x424E444C`) is **not** a hardcoded fixed list of walls/floors/roofs — it is a general-purpose **sorted-key binary dictionary (`BNDL`, endian-swapped `LDNB`)** with **24-bit big-endian packed section offsets**.

### Confirmed Functions in `Simulation.dylib` (`x86_64` virtual offsets)
| Virtual Addr | Fat Offset | Role |
|---:|---:|---|
| `0x3af340` | `0x3b3340` | Stream sniffer: peeks 4 B, matches `'BNDL'` (`0x4c444e42`) or `'LDNB'` (`0x424e444c`); allocates `0x40`-byte reader (`0xb9e720`) & calls `read_bundle` (`0xb9e7f0`) |
| `0xb9e90c` | `0xba290c` | Bundle reader magic dispatch (`'BNDL'` / `'LDNB'`) |
| **`0xb9ea1f`** | `0xba2a1f` | **Exact header validator** (magic, alignment, Table A & footer bounds checks) |
| **`0xbb0190`** | `0xbb4190` | **Exact writer prologue** (writes `magic = 0x424E444C`, `version = 3`, zeroes placeholders) |

---

## 2. Recovered C Structs & Exact Validation Rules

### Header (`40` B / `0x28`, little-endian)
```c
struct LdnbHeaderV3 {
    uint32_t magic;          // +0x00: 'LDNB' (0x424E444C) or 'BNDL' (0x4C444E42)
    uint32_t version;        // +0x04: 3
    uint32_t reserved0;      // +0x08: 0
    uint32_t reserved1;      // +0x0c: 0
    uint32_t entry_count;    // +0x10: N (34 in Streamlet Single, 33 in Havisham/Rusty)
    uint32_t table_a_off;    // +0x14: 8-byte aligned offset to Table A (N * 8 B)
    uint32_t footer_off;     // +0x18: offset to packed 24-bit BE offset table ((N + 1) * 3 B)
    uint32_t header_size;    // +0x1c: 40 (0x28); section payloads start here
    uint32_t table_b_count;  // +0x20: N (34)
    uint32_t table_b_off;    // +0x24: offset to sorted key index ((N + 1) * 12 B)
};
```

### Exact Validator Pseudocode (Recovered from `0xb9ea1f`)
```c
bool validate_ldnb_v3(const LdnbHeaderV3* h, uint32_t total_size) {
    if (h->magic != 0x424E444C) return false;
    if (h->entry_count > total_size) return false;
    if ((h->table_a_off & 7) != 0 || h->table_a_off > total_size) return false;
    if ((uint64_t)h->entry_count * 8 > (uint64_t)(total_size - h->table_a_off)) return false;
    if (h->footer_off > total_size) return false;
    if ((total_size - h->footer_off) < (h->entry_count * 3 + 3)) return false; // (N+1) * 3B BE
    if (h->header_size > total_size) return false;
    return true;
}
```

### File Layout & Sub-Tables
1. **`[0x00 .. 0x28)`** — `LdnbHeaderV3` (`40` B)
2. **`[header_size .. table_a_off)`** — Raw concatenated section payloads (indexed by footer)
3. **`[table_a_off .. table_b_off)`** — **Table A (`N × 8` B):** `{ uint32_t flags_or_type; uint32_t reserved; }` (all `34` entries are `(1, 0)` on *Streamlet Single*)
4. **`[table_b_off .. footer_off)`** — **Table B (`(N + 1) × 12` B):** sorted ascending `{ uint64_t hash_key; uint32_t section_index; }` + sentinel `(0, N)` for binary search!
5. **`[footer_off .. EOF)`** — **Offset Footer (`(N + 1) × 3` B):** **24-bit big-endian** offsets relative to `header_size` (`40`), giving exact byte slice `[hdr_sz + offs[i], hdr_sz + offs[i+1])` for each section `i`.

---

## 3. Byte-for-Byte Verification: *Streamlet Single* (`104,853` B, `20×15 = 300` Tiles)

- `entry_count = 34`, `table_a_off = 104,056` (`% 8 == 0`), `table_b_off = 104,328` (`104,056 + 34×8`), `footer_off = 104,748` (`104,328 + 35×12`), `EOF = 104,853` (`104,748 + 35×3 = 104,853` **EXACT!**).

### Notable Section Keys (`34` Keyed Blobs)
| Key Pattern | Count | Section Size | Interpretation |
|---|---:|---:|---|
| `0x0918e671` *(idx `0`)* | `1` | `676` B | Lot header block (`0x2a = 42`, **`0x9f5cff10`** signature constant) |
| `0x7b36e0d3` *(idx `14`)* | `1` | `2,140` B | Starts with **`"TREV"`** tag |
| `0xe17a612d` *(idx `28`)* | `1` | `7,488` B | Float terrain/height array (`0x3b800000`-class floats) |
| `0x1de7b2ac`, `0x251d6fdc`, `0x3e0a3111`, `0x659efbf4`, `0x90a9c827` | `5` | **`12,000` B** | **`300` tiles × `40` B** per-tile architecture grids |
| `0x42f8f4ba`, `0x65859eb2`, `0xd2af154f`, `0xe6405efa` | `4` | **`1,500` B** | **`300` tiles × `5` B** per-tile grids (flags/levels) |
| `0xa276970b`, `0xab53b0c5` | `2` | **`2,400` B** | **`300` tiles × `8` B** per-tile grids |
| `0xc59b5293` | `1` | **`300` B** | **`20 × 15 × 1` B** tile mask |
| Remaining `19` keys | `19` | `6`–`3,848` B | Lot metadata, rooms/walls/stairs/trims/roofs |

---

## 4. Clean-Room Parsing Steps for `OpenTS4-RS`
1. Read `LdnbHeaderV3` (`40` B LE) and run the 7 bounds checks from `0xb9ea1f`.
2. Read `N + 1` **24-bit big-endian** offsets from `footer_off` (`u32 = (b[0] << 16) | (b[1] << 8) | b[2]`).
3. Read `N` sorted `(key: u64, index: u32)` entries from `table_b_off` (ignoring sentinel `(0, N)`).
4. Slice each section payload directly as `buf[hdr_sz + offs[idx] .. hdr_sz + offs[idx + 1]]` — zero decompression inside `LDNB` (DBPF RefPack already wrapped the outer `ZoneObjectData`).
