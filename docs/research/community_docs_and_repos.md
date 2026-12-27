# Curated Community Documentation, Schemas & Open-Source Tooling

Additional official EA/Maxis docs, community binary templates, reverse-engineering books, and modern modding references collected for OpenTS4.

## Official & Preserved Maxis References
- **EA's Original Custom Content Guide (2014)** — Official baseline modding document covering `.package` archive structure, `Resource.cfg` priority layering, and resource key conventions.
- **Maxis Info Index (`zmilla93/Sims-4-Modding-Docs`)** — Archive preserving EA's 2014 Custom Content Guide, Maxis developer forum posts explaining technical internals, and community-updated `.bt` binary templates for `.package` resources.
- **Maxis TDESC (Tuning Descriptions)** — Official schema files describing the structure, fields, and types of *The Sims 4*'s XML tuning files.
- **Lot 51's TDESC Builder** — Modern tool/browser for inspecting and building against Maxis's TDESC tuning schemas without manually parsing raw XML descriptions.

## Binary Templates & Clean-Room Format Parsers
- **`Llama-Logic/Binary-Templates`** — 010 Editor `.bt` templates for *The Sims 4* binary formats, plus reference notes on internal world/neighborhood naming, `STBL` locale codes, and the **split YCoCg `ATI2N` texture layout inside `UI.package`**.
- **`sims4toolkit/binary-templates`** — Creator-made and bug-fixed 010 Editor binary templates for EA formats like `SimData` and Combined Tuning.
- **Sims 4 Toolkit (`@s4tk` / `sims4toolkit.com`)** — Open-source Node.js/TypeScript library with clean parsers/models for `.package`, `STBL`, `SIMDATA`, and tuning XML DOMs.
- **Sims 4 Studio & Community Format Wikis** — Long-running documentation mapping `RCOL` (`MODL`, `MLOD`, `VBUF`, `IBUF`, `MATD`), `DST`/`DDS` textures, `STBL` v5, and `SIMDATA`.

## Reverse-Engineering Books & Python Introspection
- **`how-the-sims-4-works` (`sudo-ezekiel/how-the-sims-4-works`)** — Unofficial reverse-engineering book documenting how the simulation systems and numbers work from code, tuning, and file bytes (zero bundled EA assets).
- **TS4 Unbox (`AnonBOTpl/TS4-Unbox`)** — Fast parallel Python API extractor generating clean headers and method signatures from `base.zip`, `core.zip`, and `simulation.zip` without slow full decompilation.
- **Sims 4 Modding Wiki — Python Scripting** — Community index covering script injection, custom tuning/test sets, `frozendict` handling, runtime patching, and Python-to-`.package` communication.
- **Lot 51's Simdex (`lot51.cc/simdex/resources`)** — Curated hub indexing modern modding tools, references, and injection patterns (e.g., Turbodriver's Modern Python Injector, script hot-reloading notes).

## Shaders & VFX
- **Community `PRECOMP` Shader & VFX Docs (Mod The Sims / Sims 4 Studio)** — Research documenting *The Sims 4*'s DX11 `PRECOMP` shader corpus and VFX rendering pipeline inside client packages.
