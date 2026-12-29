# The Sims 4 Resource Layer: DBPF 2.1, `Resource.cfg` & `_resourceman` (Patch `1.130.87`)

Read-only specification of The Sims 4's resource archive format (**DBPF 2.1**), **`Resource.cfg` / `Delta/` override precedence**, and the **`_resourceman`** native Python API.

**Tool:** [inspect_dbpf.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_dbpf.py) (strictly read-only, pure Python)

---

## 1. DBPF 2.1 `.package` Format

All integers are **little-endian**.

### Header (`0x00..0x60`, 96 bytes)
| Offset | Type | Field | Notes |
|---:|---|---|---|
| `0x00` | `char[4]` | `magic` | `"DBPF"` |
| `0x04` | `u32` | `major` | `2` |
| `0x08` | `u32` | `minor` | `1` |
| `0x24` | `u32` | `index_entry_count` | Number of records in index |
| `0x28` | `u32` | `index_offset_short` | Used if `index_offset_long == 0` |
| `0x2c` | `u32` | `index_size` | Index byte length |
| `0x3c` | `u32` | `flags` | Header flags |
| `0x40` | `u64` | `index_offset_long` | Primary index offset in TS4 DBPF 2.1 (e.g., `0x60` in preloaded/delta packages, end-of-file in `FullBuild`) |

### Variable-Length Index Table
Starts with a 4-byte `index_flags` bitmask:
- `0x01`: constant `type_id: u32` follows (omitted from per-entry records)
- `0x02`: constant `group_id: u32` follows
- `0x04`: constant `instance_hi: u32` follows

Each record holds (for non-constant fields):
- `type_id: u32`
- `group_id: u32`
- `instance_hi: u32`
- `instance_lo: u32` (`instance_id = (instance_hi << 32) | instance_lo`)
- `offset: u32` (byte offset into `.package`)
- `file_size_raw: u32` (bit 31 = `extended` flag; lower 31 bits = stored byte size)
- `mem_size: u32` (uncompressed byte size)
- *(if `extended`)* `compression: u16` + `committed: u16`

### Observed Compression Codes
| Code | Name | Meaning |
|---:|---|---|
| `0x0000` | `uncompressed` | Raw payload (`file_size == mem_size`) |
| `0x5A42` | `zlib` | Standard zlib stream (dominant format across all TS4 packages) |
| `0xFFE0` | `deleted` | Tombstone entry (`file_size = 0`, `mem_size = 0`) that masks base resources in delta packages |
| `0xFFFE` | `streamable_deleted` | Reserved streamable deleted flag |
| `0xFFFF` | `internal_refpack` | Legacy EA RefPack / internal compression |

---

## 2. Inspected Package Breakdown

| Package | Size | Entries | Index Off | Compression Breakdown | Top Resource Types |
|---|---:|---:|---|---|---|
| `SimulationPreload.package` (base) | `53,613,042` B | `120,361` | `0x60` | `zlib=120,361` | `CASP` (`25,790`), `SIMDATA` (`21,945`), `ClipHeader` (`21,646`), `OBJD` (`18,731`), `OBJC` (`18,558`) |
| `SimulationFullBuild0.package` (base) | `24,788,352` B | `59,820` | `0x15d07fc` | `zlib=59,581`, `uncompressed=238`, `internal_refpack=1` | `OBJD` (`10,667`), `OBJC` (`10,567`), `ClipHeader` (`9,917`), `CASP` (`7,069`), `SIMDATA` (`5,925`) |
| `SimulationDeltaBuild0.package` (base) | `70,628,857` B | `135,699` | `0x60` | `zlib=132,092`, `deleted (0xffe0)=3,449`, `uncompressed=158` | `CASP` (`25,791`), `SIMDATA` (`23,120`), `ClipHeader` (`21,698`), `OBJD` (`18,759`), `OBJC` (`18,585`) |
| `ClipHeader.package` (base) | `6,866,128` B | `21,619` | `0x60` | `zlib=21,619` | `ClipHeader` (`21,619`, 100%) |
| `Strings_ENG_US.package` (base) | `6,326,991` B | `43` | `0x60856b` | `zlib=41`, `internal_refpack=1`, `uncompressed=1` | `SWF/GFX` (`41`), `STBL` (`1`, `2.2 MB`), `0x0166038c` (`1`) |
| `Delta/EP01/SimulationDeltaBuild0.package` | `7,815,776` B | `13,005` | `0x60` | `zlib=11,743`, `deleted (0xffe0)=1,247`, `uncompressed=15` | `CASP` (`2,988`), `OBJD` (`2,164`), `OBJC` (`2,141`), `SIMDATA` (`1,933`), `ClipHeader` (`1,085`) |
| `Delta/EP01/SimulationPreload.package` | `5,123,462` B | `11,300` | `0x60` | `zlib=11,300` | `CASP` (`2,984`), `OBJD` (`2,135`), `OBJC` (`2,112`), `SIMDATA` (`2,011`), `ClipHeader` (`900`) |

> **Layout optimization:** Notice that `Preload`, `DeltaBuild`, and `ClipHeader` place the index right at **`0x60`** (immediately after the header) for fast startup indexing, whereas `FullBuild0` and `Strings_ENG_US` place it at the end of the file.

---

## 3. `Resource.cfg` & `Delta/` Precedence Rules

Directives used across `res/`, `Data/Client/`, `Data/Simulation/`, and `Delta/<PACK>/`:
- **`Priority <int>`:** Higher (less negative) priority overrides lower priority on TGI collision.
- **`PackedFile <glob>`:** Mounts `.package` archives at the current priority.
- **`DirectoryFiles <path> autoupdate`:** Mounts loose files (used in `res/Resource.cfg` for `FileType` mappings: `0x27fe5365 precomp`, `0x12952634 dat`, `0x1f886ead ini`, `0x25796dca otf`, `0x276ca4b9 ttf`).
- **`Select <FLAG> ... End`:** Conditional mount (e.g., `CONSOLETRAY`).

### Observed Priority Stack (Highest → Lowest)
| Priority | Scope | Mounted Packages |
|---:|---|---|
| `-9` | `Delta/<PACK>/ResourceClient.cfg` | `Strings_*.package` |
| `-14` | `Delta/<PACK>/ResourceSimulation.cfg` | `SimulationPreload.package` |
| `-15` | Base `Data/Client/` & `Data/Simulation/`, `Delta/<PACK>/` | `ClipHeader.package`, `SimulationPreload.package` |
| `-20` | Base & `Delta/<PACK>/` | `ClientDeltaBuild*.package`, `SimulationDeltaBuild*.package` |
| `-29` | `Delta/<PACK>/` | `magalog.package` |
| `-30` | Base & `Delta/<PACK>/` | `ClientFullBuild*.package`, `SimulationFullBuild*.package`, `Strings_*.package`, `thumbnails2.package` |
| `-35` | Base `Data/Client/` | `thumbnailsdeltabg1.package`, `thumbnailsdeltapack1.package`, `magalog2.package` |
| `-40` | Base & `Delta/<PACK>/` | `UI*.package`, `thumbnails.package`, `magalog.package` |

- **`Resource_LE.cfg` (Legacy Edition):** Strips `ClipHeader.package`, `SimulationPreload.package`, and all `*DeltaBuild*.package` entries, keeping only `-30 *FullBuild*` and `-40 thumbnails/magalog`.
- **Platform parity:** All `Resource.cfg` files are byte-identical between macOS and Windows after LF normalization (`\r\n` → `\n`).

### Verified TGI Collisions: `SimulationFullBuild0.package` vs. `SimulationDeltaBuild0.package`
- **Base entries:** `59,820`
- **Delta entries:** `135,699`
- **Overridden TGIs (in both):** **`54,779`** (`91.6%` of `SimulationFullBuild0.package` is replaced by `SimulationDeltaBuild0.package`!)
- **Deleted overrides (`0xFFE0`, `0/0 B`):** **`3,449`**

Sample verified overrides:
| TGI (`Type`, `Group`, `Instance`) | Type | Base (stored/mem, comp) | Delta (stored/mem, comp) |
|---|---|---|---|
| `0x81ca1a10` / `0x00000000` / `0x0000000000000000` | `WORLD_COLOR_TIMELINE` | `130,608 / 302,636` B (`zlib`) | `237,219 / 514,428` B (`zlib`) |
| `0x545ac67a` / `0x0017e8f6` / `0x0000000000009e7a` | `SIMDATA` | `368 / 625` B (`zlib`) | `435 / 682` B (`zlib`) |
| `0x545ac67a` / `0x0017e8f6` / `0x0000000000009e50` | `SIMDATA` | `379 / 624` B (`zlib`) | **`0 / 0` B (`deleted`, `0xffe0`)** |
| `0x545ac67a` / `0x0017e8f6` / `0x0000000000009e51` | `SIMDATA` | `379 / 625` B (`zlib`) | **`0 / 0` B (`deleted`, `0xffe0`)** |
| `0xbc4a5044` / `0x00000000` / `0x5cbcf83f81df21fb` | `ClipHeader` | `197 / 479` B (`zlib`) | `207 / 391` B (`zlib`) |
| `0x545ac67a` / `0x0017e8f6` / `0x0000000000009e46` | `SIMDATA` | `387 / 632` B (`zlib`) | `454 / 689` B (`zlib`) |
| `0x545ac67a` / `0x0017e8f6` / `0x0000000000009e47` | `SIMDATA` | `380 / 624` B (`zlib`) | **`0 / 0` B (`deleted`, `0xffe0`)** |
| `0x545ac67a` / `0x0017e8f6` / `0x0000000000009e44` | `SIMDATA` | `386 / 632` B (`zlib`) | **`0 / 0` B (`deleted`, `0xffe0`)** |

---

## 4. `_resourceman` Native API (15 Methods)

From `Simulation_x64.dll` (`PyInit__resourceman`, RVA `0xabf200`):
- **Lookup & listing:** `load`, `does_key_exist`, `list`, `list_local`, `get_name_from_key`, `get_normalized_key`, `databases`
- **Caching & preload:** `purge_cache`, `release_preload_buffers`, `make_resource_hot_swappable`
- **Change & pack hotload callbacks:** `register_change_notification`, `unregister_change_notification`, `register_pack_hotload_request_callback`, `register_pack_hotload_callback`
- **Telemetry:** `python_telemetry_event`

**Primary Python importers in `Gameplay/*.zip` (`4` modules):**
- `core.zip:sims4.resources` — main Python wrapper around `_resourceman` (exports `Key`, resource loading, caching, listing)
- `core.zip:native.animation.__init__` — imports `Key`
- `simulation.zip:interactions.constraints` — imports `Key`
- `simulation.zip:statistics.commodity` — imports `Key`

---

## 5. Takeaways for OpenTS4-RS
- **One clean virtual filesystem (VFS):** Parse `Resource.cfg` priorities (higher wins), index DBPF 2.1 headers (supporting `index_off_long` at `0x40` and constant T/G/Ihi flags), decompress `0x5A42` (`zlib`), and treat **`0xFFE0`** (`0/0` B) entries as tombstones that hide lower-priority TGIs.
- **Startup-friendly layout:** `DeltaBuild`, `Preload`, and `ClipHeader` keep their index at `0x60`, so reading only the header + index requires zero payload scanning.
- **Python never touches `.package` files directly:** All resource access goes through `_resourceman` via `core.zip:sims4.resources`.
