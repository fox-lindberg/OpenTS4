# Third-Party Apps & Libraries

OpenTS4 is licensed under the [GNU General Public License v3.0 (GPLv3)](LICENSE) and builds on the following open-source projects.

## Ruffle (ActionScript 3 / SWF Runtime)

- **Upstream Project:** [ruffle-rs/ruffle](https://github.com/ruffle-rs/ruffle)
- **Version:** `v0.7.1` (`ruffle_common`, `ruffle_core`, `ruffle_render_wgpu`)
- **License:** Dual-licensed under MIT and Apache 2.0 — **used in OpenTS4 under the MIT License**. See [LICENSE-RUFFLE](LICENSE-RUFFLE) for the preserved copyright and permission notice.
- **How it is integrated:**
  - OpenTS4 does **not** fork, vendor, or modify Ruffle's upstream source files.
  - Instead, our own bridge crate [`crates/opents4_ruffle/`](crates/opents4_ruffle) (package name **`opents4_ruffle`**, distinct from upstream Ruffle binaries/crates) depends on upstream `ruffle_common`, `ruffle_core`, and `ruffle_render_wgpu` via Cargo to render UI framebuffers over headless `wgpu`.
  - All Autodesk Scaleform `.gfx` → standard SWF rewriting, DDS/YCoCg atlas decoding, `DefineCompactedFont` mapping, and AVM2 host-bootstrap shims live in OpenTS4's own C++ layer (`src/gfx/`).
  - OpenTS4 is **not** affiliated with or endorsed by the Ruffle project; please report OpenTS4/Scaleform UI issues to OpenTS4 rather than upstream Ruffle.

## Other Dependencies

| Library | Role | License |
| :--- | :--- | :--- |
| [SDL3](https://github.com/libsdl-org/SDL) | Windowing, input, audio, and `SDL_GPU` Metal rendering | zlib License |
| [zlib](https://zlib.net/) | Compression/decompression for DBPF `0x5A42` and SWF `DefineBitsLossless2` | zlib License |
| [futures](https://github.com/rust-lang/futures-rs) | Async device/adapter init inside `crates/opents4_ruffle` | MIT / Apache 2.0 |
| [tracing](https://github.com/tokio-rs/tracing) | Forwarding `ruffle_core` AVM2 error/warning diagnostics to stderr | MIT |
