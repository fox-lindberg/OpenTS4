# Scaleform `.gfx` → Ruffle Shim Evaluation & `olympus.*` UI Audit (Patch `1.130.87`)

Read-only compatibility audit of all **`258`** Scaleform `.gfx` movies (`0x62ECC59A`) in `Data/Client/UI.package` (`100%` DBPF `zlib` `0x5A42`) specifically evaluating a **thin `.gfx` → SWF shim for Ruffle** vs. a **native clean-room UI shell**.

**Tool:** [inspect_gfx_ui.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_gfx_ui.py) (reuses [inspect_scaleform_gfx.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_scaleform_gfx.py))
**Companion doc:** [scaleform_gfx_v15_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/scaleform_gfx_v15_1_130_87.md) (headers, dimensions, `ExporterInfo` walkthroughs)

---

## 1. Census & Scaleform vs. Standard SWF Tag Delta (`258` Movies)

- **Magic / Versions:** `100%` `GFX` (`0` `CFX`); **`v15` (`160`)**, **`v14` (`84`)**, **`v17` (`14`)**; decomp sizes `804 / 1,529,074 / 6,493,199` B.
- **Only `4` Scaleform-specific tag IDs (`>= 1000`) appear anywhere across all `258` movies:**

| Tag ID | Name | Count | Ruffle `.gfx` → SWF Shim Action |
|---:|---|---:|---|
| `1000` | `ExporterInfo` | `258` | **Strip / skip** (authoring metadata only) |
| **`1005`** | `DefineCompactedFont` | **`9`** | **Convert or substitute** (`DefineFont3` tag `75` appears only `1` time; `3,157` `DefineEditText` + `2,181` `CSMTextSettings`) |
| **`1008`** | `DefineSubImage` | **`6,774`** | **Crop sub-rect** from parent `1009` atlas → emit SWF `DefineBitsLossless2` (`36`) |
| **`1009`** | `DefineExternalImage2` | **`425`** | **Decode `.dds` atlas** referenced by filename → inline bitmap |

> **Verdict on binary tags:** Only **`4`** custom tags exist, so binary `.gfx` → `.swf` conversion itself is **small and very feasible**.

---

## 2. AS3 Runtime Compatibility Delta (The Real Shim Work!)

| AS3 Namespace Family | Unique Classes | Movies Using It | Key Classes / Blockers for Ruffle |
|---|---:|---:|---|
| **`olympus.*`** *(EA's UI framework!)* | **`504`** | **`218 / 258`** (`84.5%`) | `olympus.core.widget:WidgetBase`, `ExtendableComponent`, `olympus.io`, `olympus.input`, `olympus.gamepad`, `olympus.localization`, `olympus.controls:GUIComponent`, `olympus.gui.buttons:Button`, `olympus.layout`, `olympus.views` |
| **`scaleform.*`** *(Scaleform + CLIK)* | **`77`** | **`171 / 258`** (`66.3%`) | `scaleform.gfx:{Extensions, InteractiveObjectEx, TextFieldEx, DisplayObjectEx, KeyboardEventEx}`, `scaleform.clik.core:{UIComponent, CLIK}`, `scaleform.clik.controls:{Button, TextInput, ListItemRenderer, ButtonGroup}`, `scaleform.clik.managers:FocusHandler`, `DragEvent`, `IDataProvider` |
| **`flash.*`** *(standard AVM2)* | `37` | `257 / 258` | `display`, `events`, `text`, `geom`, `utils`, `ui`, `filters`, `net`, `system`, **`external` (`155` movies)**, `accessibility` (`46`), `profiler` (`45`) |

- **Key surprise:** The entire Sims 4 UI layer is **literally built on the `olympus.*` ActionScript 3 framework** (`504` unique classes across `218` movies).
- **Shim requirement for Ruffle:** Rewriting the 4 tags is easy, **but** Ruffle would also need AS3 stubs/shims for the **`77` `scaleform.gfx` / `scaleform.clik` APIs** (especially `Extensions`, `TextFieldEx`, `DisplayObjectEx`, `InteractiveObjectEx`, `FocusHandler`, `KeyboardEventEx`). The `504` `olympus.*` classes are already compiled *inside* the `.gfx` `DoABC2` bytecode, so they run inside Ruffle's AVM2 automatically once `scaleform.*` + `ExternalInterface` are stubbed.

---

## 3. `ExternalInterface` & `ui.*` Bridge Contract (`155 / 258` Movies)

Exact clean `ui.*` command surface (`23` unique strings) to wire into `sims4.commands.execute` and the `_omega`/protobuf bus:
- **Core gameplay/UI:** `ui.dialog.respond` (`156`), `ui.dialog.pick_result` (`47`), `ui.dialog.pick_result_definiton_and_count` (`8`, *EA typo verbatim*), `ui.dialog.text_input` (`7`), `ui.aspirations.set_primary` (`6`), `ui.dialog.pick_result_family_recipe` (`1`), `ui.dialog.close_all` (`1`), `ui.inventory.set_sort_filter` (`1`), `ui.leave_organization` (`1`), `ui.toggle_silence_phone` (`1`), `ui.check_for_phone_notification` (`1`), `ui.webbrowser.show` (`1`)
- **QA / Debug (safe to no-op):** `ui.throw_error`, `ui.crashgame`, `ui.tests.run_game_state`, `ui.tests.stop`, `ui.qa.close_interaction_menu`, `ui.qa.close_magalog`, `ui.qa.close_all_modals`, `ui.debug_social_front_page`, `ui.toggle_pie_menu_visualizer`, `ui.interaction.dump_ui_state`

---

## 4. Recommendation for `OpenTS4-RS`
- **Short-term (fastest to playable UI):** Native clean-room panels (e.g., `egui`/SDL3) speaking `UI_pb2` (`71` msgs), `Dialog_pb2` (`46` msgs), `MSG_PIE_MENU_CREATE` (`6`), and the `12` core `ui.*` commands above.
- **Original-UI compatibility (longer-term, surprisingly viable!):** Embedding Ruffle **with a thin `.gfx` → SWF shim** only needs:
  1. Rewrite `1008`/`1009` (`.dds` atlas crop → `DefineBitsLossless2`), skip `1000`, substitute the `9` `1005` compacted fonts.
  2. Provide tiny AS3 stub `.swc` classes for `scaleform.gfx.*` / `scaleform.clik.*` (`77` classes total) + `ExternalInterface` wired to `_omega` / `ui.*`.

---

## 5. `DefineCompactedFont` (Tag `1005`) Complete Audit (`9 / 9` Fonts)

All **`9`** `DefineCompactedFont` tags live inside **one single shared font-library movie**: **`I=0x5c7cb2846f0fca7a`** (`6.49 MB`). Each tag stores `font_id: u16` + **null-terminated UTF-8 family name** (no length prefix) + compacted vector glyph outlines.

| `font_id` | Family Name | Tag Size (B) | Category | Ruffle Substitute Strategy |
|---:|---|---:|---|---|
| `1` | `ＤＦ華康ゴシック体W5` | `1,360,416` | Japanese CJK | System CJK / Noto Sans JP |
| `2` | `KoreanSDNRMedium Regular` | `642,373` | Korean | System Korean / Noto Sans KR |
| **`3`** | **`The Sims Sans SC`** | `37,410` | UI Latin Regular | TTF substitute |
| **`4`** | **`BentonSans Medium`** | `50,112` | UI Latin Medium | TTF substitute |
| **`5`** | **`BentonSans Bold`** | `50,639` | UI Latin Bold | TTF substitute |
| `6` | `AR HeiU30 Medium` | `4,246,859` | Chinese CJK | System CJK / Noto Sans SC |
| **`7`** | **`Sims4 Symbols`** | **`13,866`** | **Icon / Simoleon font** | Convert to `DefineFont3` (`75`) or custom SVG/TTF |
| **`8`** | **`BentonSans Regular`** | `50,800` | UI Latin Regular | TTF substitute |
| **`9`** | **`The Sims Sans SC Bold`** | `38,196` | UI Latin Bold | TTF substitute |

**Ruffle takeaway:** Only **`1` movie** (`I=0x5c7cb2846f0fca7a`) needs font handling — **`8`** of the `9` fonts map cleanly to standard TTF substitutes (Latin + CJK), leaving only **`Sims4 Symbols`** (`13.8 KB`) as a custom icon glyph font.
