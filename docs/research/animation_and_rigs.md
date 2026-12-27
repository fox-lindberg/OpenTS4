# Animation (`CLIP` / `S3CLIP`) & Skeletons (`RIG`)

## Hierarchy
- **`RIG` (`0x8EAF13DE`)**: flat parent-indexed bone hierarchy (`pos`, `rot` quaternion, `scale`, bone name, FNV-32 hash, flags). OpenTS4 parser: `src/assets/rig.{hpp,cpp}`.
- **`CLIP` (`0x6B20C4F3`)**: paired with `.clipheader`; internally embeds an **`S3CLIP`** structure with:
  1. Header / metadata (version e.g. 14, duration, tick length, tick count, target rig hash, event markers).
  2. Channels mapped to bones via FNV-32 bone-name hash.
  3. Curves & sparse/dense quantized frames.

## Critical Quantization Quirk (Rotations / Quaternions)
Community reverse-engineering (`dev.to` / Sims 4 Studio / `s3py`):
- Quaternion rotation components are packed as **12-bit magnitude indices (`0..4095`)** representing `|v| * 4095` — **not** standard 16-bit ints.
- Component **signs (`±`)** are stripped and stored separately inside the frame's **flags bitfield**.
- Decoding as unsigned 16-bit produces non-unit quaternions (`~0.93`) and exploded limbs; always recombine sign flags + 12-bit magnitude and normalize to `||q|| = 1.0`.

## Primary References
- `https://github.com/Demeterio/TS4-Animation-Browser`
- `https://github.com/garthand/s3py` (`s3py.animation` foundational `S3CLIP` logic)
