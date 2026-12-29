# Scaleform `GFX` UI Movies & AS3/`ExternalInterface` Bridge (Patch `1.130.87`)

Read-only inspection of all **`258`** Scaleform `GFX` movies (`0x62ECC59A`) inside `Data/Client/UI.package`, including SWF/GFx tag census, ActionScript 3 `DoABC2` constant-pool strings, external `.dds` atlas linkage, and cross-references against `generated.zip`.

**Tool:** [inspect_scaleform_gfx.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_scaleform_gfx.py) (strictly read-only; zero external decompiler required)
**Companion docs:** [configs_legacy_and_gfx_ui.md](file:///Users/kyle/OpenTS4-RS/research/configs_legacy_and_gfx_ui.md) · [client_host_executables.md](file:///Users/kyle/OpenTS4-RS/research/client_host_executables.md)

---

## 1. Container & Tag Census (`258` Movies in `UI.package`)

- **Magic:** **`100%` `GFX`** (`258 / 258`, zero `CFX` zlib-wrapped SWFs; DBPF handles compression).
- **GFx Versions (3 versions coexist!):**
  - **`v15`:** **`160`** (`62.0%`)
  - **`v14`:** **`84`** (`32.6%`)
  - **`v17`:** **`14`** (`5.4%`)
- **Decompressed Size (min / p50 / max):** **`804` B / `1,529,074` B / `6,493,199` B**
- **Top Canvas Dimensions:** `1024×768` (`141`), `500×375` (`83`), `550×400` (`12`), `1024×720` (`6`), `1280×720` (`2`), `1020×720` (`2`)
- **Frame Rates:** `30.0 fps` (`172`), `24.0 fps` (`83`), `31.0` (`1`), `29.0` (`1`), `32.0` (`1`)

### Top 20 SWF / Scaleform Tags
| Tag ID | Name | Total Count | Notes |
|---:|---|---:|---|
| `39` | `DefineSprite` | `11,909` | Reusable widget/movieclip hierarchies |
| `2` | `DefineShape` | `7,105` | Vector UI geometry |
| `1008` | **`DefineSubImage`** | `6,774` | Sub-rectangles inside external `.dds` atlases |
| `37` | `DefineEditText` | `3,157` | Dynamic text fields |
| `74` | `CSMTextSettings` | `2,181` | Anti-aliasing / grid fitting |
| `78` | `DefineScalingGrid` | `1,316` | 9-slice scaling rules |
| `71` | `ImportAssets2` | `692` | Shared movie-to-movie widget imports |
| `32` | `DefineShape3` | `668` | |
| `26` | `PlaceObject2` | `588` | |
| `1009` | **`DefineExternalImage2`** | `425` | External `.dds` atlas texture links |
| `1` | `ShowFrame` | `422` | |
| `1000` | `ExporterInfo` | `258` | `1` per movie (carries original `.fla`/panel name) |
| `69` | `FileAttributes` | `258` | `1` per movie |
| `9` | `SetBackgroundColor` | `258` | `1` per movie |
| `82` | **`DoABC2`** | `258` | `1` per movie (AS3 bytecode + constant pool) |
| `76` | `SymbolClass` | `258` | `1` per movie |
| `0` | `End` | `258` | `1` per movie |

---

## 2. AS3 / `ExternalInterface` Bridge & Protobuf Linkage

- **`155 / 258` movies** import `flash.external.ExternalInterface`.
- **`135` movies** embed the **same shared AS3 UI framework** (`~23,000–29,856` ABC strings each), baking protobuf descriptors directly into ActionScript 3.

### Top `ui.*` Bridge Commands Found in ABC Pools
| Command / String | Movies | Role |
|---|---:|---|
| **`ui.dialog.respond`** | `156` | Dialog button/choice response |
| **`ui.dialog.pick_result`** | `47` | Picker dialog selection |
| `ui.dialog.pick_result_definiton_and_count` | `8` | Definition/count picker *(EA typo `definiton` verbatim!)* |
| `ui.dialog.text_input` | `7` | Text input dialog response |
| `ui.aspirations.set_primary` | `6` | Aspiration selection |
| `ui.dialog.pick_result_family_recipe`, `ui.dialog.close_all`, `ui.inventory.set_sort_filter`, `ui.leave_organization`, `ui.toggle_silence_phone`, `ui.check_for_phone_notification`, `ui.webbrowser.show` | `1` each | Feature-specific panel actions |
| `ui.throw_error`, `ui.crashgame`, `ui.tests.run_game_state`, `ui.tests.stop`, `ui.qa.close_*` | `135` / `1` | Embedded QA / debug commands |

### `generated.zip` Protobuf Cross-References
| Protobuf Module | Unique Matches | Top Referenced Messages |
|---|---:|---|
| **`UI_pb2`** | **`71`** | `ShowMapView` (`156`), `HouseholdLocationStatus` (`156`), `IconInfo` (`144`), `UiScreenSlam` (`135`), `InventoryItemSortData` (`135`), `BoundObjectUpdate` (`135`), `Calendar` (`135`), `BuildBuyLockUnlock` (`135`) |
| **`Dialog_pb2`** | **`46`** | `UiDialogPicker` (`164`), `SimPickerRowData` (`159`), `UiDialogMessage` (`144`), `ObjectPickerRowData` (`143`), `UiDialogChoiceMessage` (`137`), `UiDialogNotification` (`137`) |
| **`GameplaySaveData_pb2`** | **`12`** | `DynastyMemberData` (`137`), `OrganizationData` (`136`), `CollectionData` (`135`), `FamilyTreeEdge` (`135`), `HorseCompetitionData` (`3`) |
| **`Exchange_pb2`** | **`3`** | `SocialFeedSubMessage` (`135`), `ExchangeFetchPlayerStatistics` (`3`), `ExchangeHashtagTrendsMessage` (`1`) |
| **`Consts_pb2`** | **`2`** | `ManagerObjectId` (`138`), `DefinitionGeoPair` (`135`) |

---

## 3. External Image / Atlas Linkage (`DefineExternalImage2`)
Movies reference packed **`.dds` texture atlases by filename** (`425` `DefineExternalImage2` tags) sliced into icons/widgets via `6,774` `DefineSubImage` tags:
- `siminfoclubpanel_I1.dds`, `screenshotviewer_I1.dds`, `pressstart_I1.dds`, `ime_I1.dds`, `horsecompetitionselector_I5.dds`, `epiccarddialog_I6.dds`, `epiccarddialog_IA.dds`

---

## 4. Concrete Movie Walk-Throughs (`5` Named Panels)

| `ExporterInfo` Name | `instance_id` | Ver | Size | Canvas / FPS | Tags | ABC Strings | External `.dds` Atlases |
|---|---|---:|---:|---|---:|---:|---|
| **`piemenu`** | `0xf335c695884b7e64` | `v15` | `1,584,565` B | `400×400` @ `30` | `107` | `23,095` | `piemenu_I1.dds` |
| **`buildbuynavigation`** | `0x82c9414e81f7359f` | `v15` | `1,934,852` B | `1024×720` @ `30` | **`1,738`** | `24,312` | `buildbuynavigation_IE.dds`, `buildbuynavigation_I1.dds` |
| **`buildbuyinventory`** | `0x8f73b2baf7616fb7` | `v15` | `1,582,734` B | `1024×720` @ `30` | `69` | `23,175` | `buildbuyinventory_IA.dds` |
| **`caslibrary`** | `0x89d13757c58c2e05` | `v15` | `1,699,534` B | `550×400` @ `30` | `328` | `24,295` | `caslibrary_I9.dds` |
| **`pressstart`** | `0xaf319b505e530632` | `v15` | `6,888` B | `1024×768` @ `30` | `47` | `112` | `pressstart_I1.dds` |

---

## 5. Clean-Room UI Replacement Strategy (`OpenTS4-RS`)
You do **not** need to embed Flash or Scaleform to replace The Sims 4's UI shell:
- **Thin contract:** The entire UI layer talks to the simulation using `UI_pb2` (`71` msgs), `Dialog_pb2` (`46` msgs), `MSG_PIE_MENU_CREATE` (`6`), and a handful of `ui.*` commands (`ui.dialog.respond`, `ui.dialog.pick_result`, `ui.dialog.text_input`, `ui.aspirations.set_primary`).
- **Easiest first clean-room panels:** `pressstart` (`112` ABC strings), `piemenu` (`400×400` radial menu driven by `MSG_PIE_MENU_CREATE`), dialogs (`UiDialogMessage` / `UiDialogPicker` → `ui.dialog.respond`), and minimal `live` HUD / speed controls (`SET_GAME_TIME`, `clock._set_milliseconds_per_sim_second`).
- **Asset reuse:** External `.dds` atlases referenced by `DefineExternalImage2` (`1009`) + `DefineSubImage` (`1008`) rects can be read directly without running AS3 bytecode.
