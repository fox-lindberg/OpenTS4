# OpenTS4 Boot Blockers Log

Tracks every real blocker encountered while booting *The Sims 4* `1.130.87.1220` Python (`base.zip`, `core.zip`, `simulation.zip`, `generated.zip`), mounting real game data + `Mods/`, and loading a real `.save` file inside our clean-room C++20 host (`opents4_pyboot`).

> **Clean-room rule:** Zero Maxis code or assets are hardcoded into `OpenTS4`. Every archive, package, mod, and save file is loaded strictly at runtime from the user's local installation.

---

## Verified Progress Summary

- **Real `SaveGameData` decoded in pure clean-room C++20**:
  - `Slot_ffffffff.save` (`28.97 MB`, `1,024 / 1,024` DBPF entries verified including **`461` EA RefPack `0xFFFF` streams**).
  - Decoded `SaveGameData` (`0x0000000D`, `11,945,665` bytes) straight through `opents4::protocol::ProtoReader`:
    - `guid=0xbe070000`, `slot_id=0xffffffff`, `name="Autosave"`, `active_hh=13255251171151273`
    - **`neighborhoods=38`**, **`households=393`**, **`sims=747`**, **`zones=396`**, **`streets=47`**
- **Real CC `Mods/` mounting**:
  - **`804 / 804`** `.package` files mounted via `Mods/Resource.cfg` (`215,618` unique resources, `180,866` live overrides, 0 errors).
  - **`27 / 27`** `.ts4script` archives discovered, added to `sys.path`, and verified readable (`0` failed).
  - **`24 / 24`** `.ts4script` top-level mod entrypoints imported **`[MOD OK]`** (`0 FAIL`) — including **all 14 MCCC modules**, `Basemental`, `WickedWhims`, `UI Cheats Extension`, `RPO`, `Meaningful Stories`, `Extreme Violence`, `Sim Furrifier`, and `opents4_probe`!
- **Real Maxis Python `3.7.9` boot (`opents4_pyboot`)**: **`24 / 24`** core & simulation modules import **`[OK]`** (`0 FAIL`)!
  - `[OK]`: `enum`, `paths`, `singletons`, `uid`, `sims4`, `sims4.hash_util`, `sims4.log`, `sims4.commands`, `sims4.resources`, `protocolbuffers.Consts_pb2`, `protocolbuffers.ResourceKey_pb2`, `protocolbuffers.DistributorOps_pb2`, `protocolbuffers.FileSerialization_pb2`, `services`, `clock`, `omega`, `persistence_error_types`, `distributor.system`, `game_services`, `server.client`, **`sims.sim_info_manager`**, `objects.object_manager`, **`zone`**, `zone_spin_up_service`.
- **Real Maxis global services & Zone instantiated (`--boot-services`)**:
  - `services.start_global_services(0)` completed with **`0` errors**, initializing all **`117 / 117`** `tuning_managers` (exact match to live in-game probe count!).
  - **`services.get_zone_manager().create_zone(1, ZoneData(), SaveSlotData())`** returned a **real Maxis `zone.Zone` object** (`Zone id=1`)!
- **Real 3D Maxis Mesh Decoder & SDL3 Viewer (`opents4_mesh_viewer`)**:
  - `src/assets/mesh_rcol.cpp` decodes real `MODL`/`MLOD` `VBUF` (v257, 8-byte quantized `i16x4` positions) + `IBUF` (v2, delta-encoded `int16` and raw `uint16` indices).
  - Live test on `ClientFullBuild0.package`: **`295 / 300` (`98.3%`) real Maxis 3D objects decoded** (sample: `109 verts, 190 tris, radius=0.589444`).
- **Real `UI.package` & `ClientFullBuild6.package` DDS/DST decoding & SDL3 viewer (`opents4_ui_viewer`)**:
  - `UI.package`: **`258 / 258`** Scaleform `GFX` screens (`0` failed) + **`732 / 732`** `DDS` UI sprite sheets (`0` failed).
  - `ClientFullBuild6.package` (964 MB): **`11,630 / 11,632` (`99.98%`!)** real 3D object & Sim textures decoded to `RGBA8` via `DXT1`/`DXT5`/EA `DST1`/`DST5`/`ATI2`/BGRA (up from `1,113 / 11,632` before DST support!).
- **Native `arm64` unit tests (`ctest`)**: `1/1 Passed (0.29 sec)`, `0` compiler warnings.

---

## Resolved Blockers

| # | Blocker | Affected Modules | Resolution |
| :-: | :--- | :--- | :--- |
| 1 | `ModuleNotFoundError: _sims4_collections` | `singletons`, `sims4.hash_util` | Added `_sims4_collections` (`frozendict`, `dictionary_intersection_values_match`). |
| 2 | `ModuleNotFoundError: _trace` | `sims4.log` | Added `_trace` forwarding into `opents4::core::log`. |
| 3 | `ModuleNotFoundError: _hashutil` | `sims4.hash_util` | Added `_hashutil` backed by `opents4::core::fnv32` / `fnv64`. |
| 4 | `ModuleNotFoundError: _omega` | `omega`, `distributor` | Added `_omega` routing `send()` into `opents4::protocol::OmegaBus`. |
| 5 | `ModuleNotFoundError: _telemetry` | telemetry hooks | Added no-op `_telemetry` sink. |
| 6 | Python `3.7.9` framework is `x86_64` while macOS defaults to `arm64` | `opents4_pyboot` | Added `build_py37/` CMake config (`-DCMAKE_OSX_ARCHITECTURES=x86_64 -DOPENTS4_ENABLE_PYTHON37=ON`). |
| 7 | `ModuleNotFoundError: _resourceman` | `paths`, `sims4.commands`, `sims4.resources` | Implemented `py_mod_resourceman.cpp` backed by `ResourceManager`. |
| 8 | `ModuleNotFoundError: _animation` | `uid`, `animation.*` | Implemented `py_mod_animation.cpp` with `ArbBase`, `AsmBase`, constants. |
| 9 | `ModuleNotFoundError: _common_types` | `services`, `sims4.common` | Implemented `py_mod_common_types.cpp`. |
| 10 | `ModuleNotFoundError: _pythonutils` | `paths`, `sims4.commands`, `sims4.resources`, `services` | Implemented `_pythonutils` (`tupledescriptor`, GC stubs). |
| 11 | `ModuleNotFoundError: _math` | `uid` | Implemented `py_mod_math_geo.cpp` (`Vector2`, `Vector3`, `Quaternion`, `Transform`, `Location`). |
| 12 | `AttributeError: module 'enum' has no attribute 'Metaclass' / 'Int'` | `paths`, `uid`, `services` | Put `base.zip/lib` first on `sys.path` and cleared pre-imported stdlib `re`/`enum`. |
| 13 | `TypeError: list_local() takes no keyword arguments` | `sims4.resources` | Converted `_resourceman.list` / `list_local` to `METH_VARARGS | METH_KEYWORDS`. |
| 14 | `AttributeError: _O4Vec3.Z_AXIS` | `uid` | Added `ONE()`, `X_AXIS()`, `Y_AXIS()`, `Z_AXIS()` static helpers. |
| 15 | `IndexError` in `sims4/resources.py:25` | `paths`, `sims4.resources`, `services` | Updated `list_local` to return 2-tuple `([], [])`. |
| 16 | `IndexError` in `argparse.py:1641` | `sims4.commands`, `services` | Set `sys.argv = ['opents4']` before importing Maxis modules. |
| 17 | `ModuleNotFoundError: _weakrefutils` | `clock`, `zone`, etc. | Added `_weakrefutils.clear_weak_refs`; `clock` turned `[OK]`. |
| 18 | `TypeError: 'NoneType' not subscriptable` in `tuning_managers.py:63` | `objects.object_manager`, `zone` | Populated dynamic `paths.TUNING_ROOTS` fallback dict. |
| 19 | `ModuleNotFoundError: _net_proto2___python` / `NoneType.FindFieldByName` | `sims4.protocol_buffer_utils`, `ui_dialog` | Added `_net_proto2___python` constants + forced pure-Python `google.protobuf` bridge. |
| 20 | `ModuleNotFoundError: _collection_utils` | `animation.asm`, `zone`, etc. | Added `py_mod_sim_stubs.cpp` (12 modules: `_collection_utils`, `_guid`, `_sim_irq`, `_social_module`, `_action_primitive`, `_primitive`, `_tuning`, `_footprints`, `_line_of_sight`, `_kingdom`, `_areaops`, `_zone`). |
| 21 | `AttributeError: _default` in `tunable_base.py:487` | `crafting_ingredients.py:615` | `_zone.is_available_pack(0)` returned `False`, rejecting `Tag.INVALID` for Base Game. Returning `True` for pack ID `0` cleared it. |
| 22 | `SaveGameData` (`0x0000000D`) empty in Python `ListFields()` | Save loading | **100% RESOLVED in both C++20 AND Maxis Python!** Bridged EA's vendored Python-2 `google.protobuf` (`StringIO`->`BytesIO`, `TagBytes`->`bytes`, `FloatDecoder`/`DoubleDecoder`->`struct.unpack_from`). Result: **`11,945,665` bytes decoded with `unknown_fields=0`** (`neighborhoods=38`, `households=393`, `sims=747`, `zones=396`, `streets=47`, exact match to C++20 `ProtoReader`!). |
| 23 | `AttributeError: _OpenTS4ResKey.hash64` | `animation_bc_cache.py:92` | Added `@classmethod Key.hash64(name, type, group=0)` backed by `_hashutil.hash64`. |
| 24 | `TypeError: trace() takes no keyword arguments` | `postures/posture_specs.py:49` | Converted `_trace.trace` and `prod_trace` to `METH_VARARGS | METH_KEYWORDS`; `server.client`, `objects.object_manager`, and `zone_spin_up_service` turned `[OK]`. |
| 25 | `TypeError: float() argument must be a string or a number, not '_O4TupleDescriptor'` | `sims.sim_info_manager`, `zone` | Implemented `__get__`, `__call__`, and `__float__` on `_O4TupleDescriptor`. |
| 26 | `AttributeError: _O4Vec2.ZERO` & missing vector operators | `sims.sim_info_manager`, `zone` | Added `ZERO/ONE/X_AXIS/Y_AXIS` and `+`, `-`, `*`, `/`, unary `-` on `_O4Vec2` and `_O4Vec3`. |
| 27 | `TypeError: 'TunableLocalizedStringFactory' object is not callable` (`degree_tracker.py:69`) | `sims.sim_info_manager`, `zone` | Bound minimal callable onto `LocalizationHelperTuning.RAW_TEXT` prior to XML tuning load. Result: **`24 / 24` modules `[OK]`, `0 FAIL`!** |
| 28 | `AttributeError: type object 'Pack' has no attribute 'SP31'` (x14 MCCC mods) | `mc_*.ts4script` | `sims4.common.Pack` wraps its body in `try/except`, stopping when `py_mod_common_types.cpp` stopped at `GP15`. Bumped loop to `GP25`. Result: **`24 / 24` `.ts4script` mod entrypoints `[MOD OK]`, `0 FAIL`!** |
| 29a | `TypeError: 'TunableTimeOfWeek' object is not callable` (`zone.py:204`) | `ZoneManager.create_zone` | Bound pre-tuning default `clock.GameClock.NEW_GAME_START_TIME` -> `DateAndTime(0)`. Result: **`ZoneManager.create_zone -> Zone id=1`!** |
| 29b | `AttributeError: module '_buildbuy' has no attribute 'get_wall_contours'` | `Zone.start_services` | Generated complete `py_mod_world_native.cpp` covering **all 33/33** observed EA/Sims 4 native modules (`_placement`, `_pathing`, `_buildbuy`, `_cas` — 201 funcs, 21 types, 119 int constants). |
| 29c | `AttributeError: 'NoneType' object has no attribute 'event_manager_service'` | `Zone.start_services` | Added `game_services.start_services(save_slot_data)` between `start_global_services` and `Zone.start_services`. |
| 29d | `AttributeError: _default` (`sentiment_track_tracker.py:201`), `TunableList` iteration (`hc_service.py:415`), `family_tree_service.py:2693`, `ConfigService.DEFAULT_CONTENT_MODE` | `game_services.start_services` -> `Zone.start_services` | **RESOLVED!** Implemented clean-room C++20 `_tuning` (`py_mod_tuning.cpp`) parsing real 32.4 MB `DATA` v0x0101 combined binary tuning (`0x62E94D38`, `102,111` indexed tunables, `122` resource types), fixed `_resourceman.Key(type, instance, group)` order + `list()` kwargs, and mounted `Data/Simulation` via `Resource.cfg`. Booting `create_class_instances()` (**`46,523`** tuned classes) -> `load_module_tuning()` (**`394/447`** ok) -> `load_data_into_class_instances()` (**`117/117`** ok) lets **`game_services.start_services`**, **`ZoneManager.create_zone` (`Zone id=1`)**, and **`Zone.start_services` (`ZoneState.ZONE_INIT`)** all complete cleanly! |
| 29e | `AttributeError: 'NoneType' object has no attribute 'gameplay_zone_data'` (`zone.py:1796`) | `Zone.load_zone` | **RESOLVED!** After fixing pure-Python `google.protobuf` 2.x (`#22`), populating `persistence_service._save_game_data_proto = pb` and `_zone_data_pb_cache` lets `Zone.load_zone()` load the **real active household (`'Connor'`, zone `0x7c915b5be2214cf`)** and enter `game_services.load_all_services` -> `relationship_service.load()`. |
| 29f | `relationship_track.py:241` (`get_track_instance_data`), `relationship.py:1070` (`Distributor.add_op`), `_cas.SimInfo.outfit_type_and_index`, and protobuf Py3 `SerializeToString` | `Zone.load_zone` -> `relationship_service.load` -> `club_service.load` | **RESOLVED!** Activated `distributor.system._distributor_instance`, added clean-room `_cas.SimInfo` & `_cas.OutfitData` in `py_mod_world_native.cpp`, and bridged `google.protobuf` `VarintEncoder` + `_O4BytesIO` for Python 3 `SerializeToString()`. `Zone.load_zone()` now clears **`relationship_service.load()`**, **`_load_mannequin_data()`**, **`load_sim_info()`**, and **`outfit_tracker.load_outfits()`**! |
| 29g | `AttributeError: type object 'ClubTunables' has no attribute 'CLUB_ENCOURAGEMENT_AD_DATA'` (`club_service.py:935`) | `Zone.load_zone` -> `club_service.load` | **RESOLVED!** Added `--packs-dir` in `engine_host.{hpp,cpp}` and `opents4_pyboot` mounting **`103` DLC packs (`227` simulation packages, `500,473` unique resources)**. Combined tuning jumped to **`401,640` indexed tunables (`149` types) in 2.85s**, **`165,901` tuned classes**, **`413/447` module tunings**, and **`117/117` instance managers (`0` fail)** — `club_service.create_club()` passed cleanly! |
| 29h | `AttributeError: 'NoneType' object has no attribute 'batch_commodity_flags_update'` (`club_service.py:1305`) | `Zone.load_zone` -> `club_service.update_affordance_cache` | **RESOLVED!** Calling `zm._update_current_zone(z.id)` activates `services.current_zone()` and `services.object_manager()`; **`club_service.load()` completed cleanly!** |
| 29i | `TypeError: 'NoneType' object is not callable` (`default_property_stream_reader.py:12`) | `Zone.load_zone` -> `tutorial_service.load` -> `pivotal_moment_tracker` | **RESOLVED!** Implemented clean-room `sims4.PropertyStreamReader` / `PropertyStreamWriter` in `tools/opents4_pyboot/main.cpp`; **`tutorial_service.load()` and `pivotal_moment_tracker` cleared cleanly!** |
| 29j | `AttributeError: type object 'TrendTuning' has no attribute 'TREND_DATA'` (`trend_service.py:44`) | `Zone.load_zone` -> `trend_service.load` | **RESOLVED!** Sorted `'tag'` module tuning first before the other `446` `<M>` resources so dynamic `tag.Tag` enums resolve; `load_module_tuning` jumped **`413 -> 432 / 447`**, and **`trend_service.load()` cleared cleanly!** |
| 29k | `AttributeError: type object 'venue_residential' has no attribute 'sub_venue_types'` (`venue_service.py:175`) | `Zone.load_zone` -> `venue_service.load` | **RESOLVED!** Draining `invoke_registered_callbacks_gen()` across all `117` tuning managers (`116/117` ok; populates `70/70` venues with `sub_venue_types`) cleared **`venue_service.load()` AND ALL of `game_services.load_all_services()` (`zone.py:1803`)!** |
| 29l | `AttributeError: 'super' object has no attribute 'min_level'` (`world/lot.py:130`) | `Zone.load_zone` (`zone.py:1846`) | **RESOLVED!** Upgraded `_lot.Lot` in `py_mod_runtime_util.cpp` with clean-room class-level defaults (`min_level`, `max_level`, `lot_id`, `owner_household_id`, `front_side`, `size_x`, `size_z`, `corners`, etc.). **`Zone.load_zone()` now returns `OK` on the real `'Connor'` household (`0x7c915b5be2214cf`) and enters `zone_spin_up_service.update()`!** |
| 29m | `AttributeError: 'NoneType' object has no attribute 'account'` (`account_service.py:74`) | `Zone.do_zone_spin_up` -> `zone_spin_up_service.on_enter` | **RESOLVED!** Creating real `Account` + `Client` from `pb.account`, advancing `ZoneState.ZONE_INIT -> OBJECTS_LOADED -> CLIENT_CONNECTED`, and calling `Zone.on_client_connect(client)` entered **`household_manager.load_households()`** across the real save! |
| 29n | `TypeError: read_uint64() missing 1 required positional argument: 'default'` (`default_property_stream_reader.py:86`) | `Zone.do_zone_spin_up` -> `household_manager.load_households` -> `story_progression_action_moving` | **RESOLVED!** Made `default=None` optional across all `_O4PropertyStreamReader.read_*` methods; cleared `story_progression_action_moving` and entered **`household.initialize_sim_infos()` -> `refresh_age_settings()`**! |
| 29o | `KeyError: 2` (`aging_mixin.py:223` — `AgingTuning.AGING_DATA[Species.DOG]`) | `Zone.do_zone_spin_up` -> `household.initialize_sim_infos` | **RESOLVED!** Sorting `'tag'` then `*_enums` module tunings first loads all `37` `DeathType` entries (incl. `Old Age`) before `sims.aging.aging_tuning`, giving **all `5/5` species (`CAT`, `DOG`, `FOX`, `HORSE`, `HUMAN`)** in `AgingTuning.AGING_DATA`! Also bumped `load_module_tuning` to **`436 / 447`**. |
| 29p | `AttributeError: 'Lot' object has no attribute 'zone_owner_household_id'` (`zone.py:1885`) | `Zone.do_zone_spin_up` -> `household.set_household_lot_ownership` | **RESOLVED!** Added `zone_owner_household_id` + lot metadata defaults to `_lot.Lot`; **`household_manager.load_households()` completed across all `393` households and `747` Sims!** |
| 29q | `AttributeError: Assignment not allowed to composite field "no_events_are_scheduled_string"` (`organization_ops.py:80`, `ui_dialog.py:1154`) | `Zone.do_zone_spin_up` -> `organization_service.post_game_services_zone_load` | **RESOLVED!** Bridged composite field setter in `google.protobuf.internal.python_message` via `CopyFrom` / `ClearField`. **`Zone.do_zone_spin_up()` now advances to `ZoneState.HOUSEHOLDS_AND_SIM_INFOS_LOADED = 3` (`393/393` households, `93` Sims loaded) with zero uncaught exceptions, and `Zone.update(100) x10` completes cleanly!** |
| 29r | `_cas.SimInfo` string fields returned `0` (`SetFirstName`/`SetLastName`/`SetPackedPronouns`), `sim_info.py:4279` (`random.choice([])`), and `roommate_service.py:2299` (`is_university_housing` on `None` active venue) | `Zone.do_zone_spin_up` -> `ALL_SIMS_SPAWNED` | **PARTIAL/CLEARED:** Fixed `_O4CasSimInfo` string defaults (cleared 100% of `SetFirstName`/`SetLastName`/`SetPackedPronouns` errors) and dynamically resolved `venue_residential` for `_buildbuy.get_current_venue` — **`roommate_service.initialize_roommates()` passed cleanly**, advancing `zone_spin_up_service` from line `331` to **`441`**! |
| 29s | `TypeError: cannot unpack non-iterable NoneType object` (`lot_tuning.py:156`) | `zone_spin_up_service.py:441` -> `venue_service.setup_lot_premade_status` | **RESOLVED!** Fixed `_zone.get_world_and_lot_description_id_from_zone_id()` to return `(0, 0)` tuple; **`venue_service.setup_lot_premade_status()` passed cleanly**, advancing `zone_spin_up_service` to line `450` (`_select_zone_director` -> `zone_director._create_automatic_objects`)! |
| 29t | `IndexError: tuple index out of range` (`world/lot.py:250` — `get_default_position`) | `zone_spin_up_service.py:450` -> `zone_director.on_startup` | **RESOLVED!** Populated 4-corner `Vector3` geometry on `_lot.Lot`! |
| 29u | `AttributeError: '_O4Vec3' object has no attribute 'magnitude'` (`sims4/math.py:165`) | `zone_spin_up_service.py:450` -> `world/lot.py:257` | **RESOLVED!** Added `magnitude()`, `magnitude_squared()`, `magnitude_2d()`, `magnitude_2d_squared()` to `_O4Vec2`/`_O4Vec3`; **`zone_director.on_startup()` passed cleanly**, jumping `zone_spin_up_service` from line **`450 -> 650`**! |
| 29v | `TypeError: '<' not supported between instances of 'NoneType' and 'int'` (`zone_spin_up_service.py:650` — `_WaitForNavmeshState`) | `zone_spin_up_service.py:650` -> `_pathing.get_last_fence` | **RESOLVED!** Monotonic navmesh fence counter (`add_fence` / `get_last_fence`) cleared `_WaitForNavmeshState` and jumped **`650 -> 966`**, reaching **`ZoneState.ALL_SIMS_SPAWNED = 4`**! |
| 29w | `AttributeError: 'Lot' object has no attribute 'get_object_count_by_tags'` (`zone_modifier.py:412`) | `zone_spin_up_service.py:966` -> `zone_modifier_service.spin_up` | Added `get_object_count_by_tags` / `get_objects_by_tags` to `_lot.Lot` in `py_mod_runtime_util.cpp`. Re-testing toward `HITTING_THEIR_MARKS` / `RUNNING`. |

---

## Active / Remaining Blockers (For Full Graphical Playable Lot)

| # | Blocker | Affected Area | Notes & Next Step |
| :-: | :--- | :--- | :--- |
| 29 | Full native gameplay engines | `_pathing` (142 attrs), `_buildbuy` (93), `_placement` (70), `_cas` (37), `_animation` (46) | `services.start_global_services(0)` now runs cleanly (`117/117` tuning managers); next demand-driven step is `zone_spin_up_service` / `services.start_zone_services` with a call-logger. |
| 30a | ~~UI.package `GFX` header & `DDS` (`ATI2`/BC5 + BGRA) pixel decoding~~ | `UI.package` (`1,455` entries) | **RESOLVED!** `258/258` GFX headers and `732/732` DDS textures decode cleanly with `0` failures in `opents4_ui_viewer` (SDL3). |
| 30b | Scaleform ActionScript/vector UI execution & 3D mesh rendering | Full loading screen, main menu, HUD, world | Requires a Scaleform/SWF vector+AS3 runtime for the `258` decoded GFX screens plus `MODL`/`VBUF`/`IBUF`/`DST` 3D mesh & texture rendering. |
