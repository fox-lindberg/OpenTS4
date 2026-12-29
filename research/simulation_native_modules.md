# The Sims 4 `Simulation_x64.dll` Native Modules & Python Call-Graph (Patch `1.130.87`)

Read-only inventory of all **47** PE exports in `Simulation_x64.dll` (**6** host↔simulation C ABI functions + **41** built-in CPython 3.7 native modules), cross-referenced against `.pyc` bytecode in `base.zip`, `core.zip`, and `simulation.zip`.

**Tool:** [inspect_simulation_dll.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_simulation_dll.py)

**Targets inspected:**
- `~/OpenTS4-RS/iwin/The Sims 4/Game/Bin/Simulation_x64.dll` (SHA-256: `58f4b65ec85e48300b50d44f8fff0152af9352ba497c6e2b5909267a3548fdb5`)
- `~/OpenTS4-RS/iwin/The Sims 4/Data/Simulation/Gameplay/` (`base.zip`, `core.zip`, `simulation.zip` — byte-identical to macOS)

> **Why Windows first?** macOS `Simulation.dylib` only exports the 6 host C ABI functions; Windows `Simulation_x64.dll` exports all 47 symbols, revealing every built-in Python module and `PyModuleDef` by exact name. All **41 / 41** `PyModuleDef` and `PyMethodDef[]` tables decoded cleanly.

---

## 1. Host ↔ Simulation C ABI (6 Exports)

| Ordinal | Export | RVA | File Offset |
|---:|---|---|---|
| 41 | `SetTelemetryTrampolineFunctions` | `0xd2f30` | `0xd2330` |
| 42 | `dllGetAutosaving` | `0x2bbf0` | `0x2aff0` |
| 43 | `dllInit` | `0x2bc00` | `0x2b000` |
| 44 | `dllSetAutosaving` | `0x2bc60` | `0x2b060` |
| 45 | `dllShutdown` | `0x2bc70` | `0x2b070` |
| 47 | `load` | `0x2bca0` | `0x2b0a0` |

---

## 2. Highest-Traffic Native Modules (Ranked by Python Import Sites)

| Rank | Python Module | Export Name | Methods | Py Modules | Import Sites | Role |
|---:|---|---|---:|---:|---:|---|
| 1 | `_math` | `PyInit__math` | 2 | 40 | 42 | `minimum_distance`, `mod_2pi` |
| 2 | `_sims4_collections` | `PyInit__Sims4Collections` | 1 | 35 | 35 | `dictionary_intersection_values_match` |
| 3 | `_animation` | `PyInit___animation` | 7 | 6 | 21 | `get_initial_offset_for_clip`, `get_joint_transform_from_rig`, `get_joint_name_for_hash_from_rig`, ... |
| 4 | `_zone` | `PyInit__zone` | 24 | 5 | 5 | `add_sim`, `remove_sim`, `invite_sims_to_zone`, ... |
| 5 | `_resourceman` | `PyInit__resourceman` | 15 | 4 | 5 | `purge_cache`, `databases`, `make_resource_hot_swappable`, ... |
| 6 | `_trace` | `PyInit__trace` | 9 | 3 | 3 | `config`, `reset`, `set_level`, ... |
| 7 | `_perf_api` | `PyInit__perf_api` | 4 | 1 | 3 | `rename`, `set_counter`, `add_counter`, ... |
| 8 | `_pythonutils` | `PyInit__pythonutils` | 3 | 3 | 3 | `set_function_closure`, `try_highwater_gc`, `change_gc_policy` |
| 9 | `_weakrefutils` | `PyInit__weakrefutils` | 1 | 3 | 3 | `clear_weak_refs` |
| 10 | `_pathing` | `PyInit__pathing` | 55 | 2 | 2 | `get_walkstyle_info`, `get_walkstyle_info_full`, `has_walkstyle_info`, ... |
| 11 | `_profile` | `PyInit__profile` | 4 | 2 | 2 | `manitude_test_function`, `no_op_function`, `print_object_ref`, ... |
| 12 | `_hashutil` | `PyInit_HashModule` | 3 | 2 | 2 | `hash32`, `hash64`, `unhash64` |

> **Note on import-site counts:** High-surface subsystems like `_buildbuy` (`93` methods), `_pathing` (`55`), `_cas` (`35`), `_zone` (`24`), `_placement` (`18`), and `_areaops` (`14`) are each imported through 1–2 Python wrapper modules (e.g., `build_buy.py`, `routing/__init__.py`, `sims4/cas.py`) that re-export/dispatch them across the entire simulation. `_math` (`42` sites), `_sims4_collections` (`35` sites), and `_animation` (`21` sites) are imported directly throughout gameplay code.

---

## 3. Renamed Export → Python Module Mappings

Several PE exports register under a different Python module name in `PyModuleDef.m_name`:

| PE Export | Registered `PyModuleDef.m_name` |
|---|---|
| `PyInit_HashModule` | `_hashutil` |
| `PyInit__CollectionUtils` | `_collection_utils` |
| `PyInit__CommonTypes` | `_common_types` |
| `PyInit__LineOfSight` | `_line_of_sight` |
| `PyInit__ProfanityFilter` | `_profanity_filter` |
| `PyInit__PythonPersistenceModule` | `_persistence_module` |
| `PyInit__Sims4Collections` | `_sims4_collections` |
| `PyInit___animation` | `_animation` |
| `PyInit__ops` | `_areaops` |
| `PyInit__social` | `_social_module` |
| `init_net_proto2___python` | `_net_proto2___python` |

---

## 4. Categorized Native Module Catalog (All 41 Modules)

### Core Runtime, IPC & Host Bridge

| Python Module | Export | RVA | Methods | PyMods / Sites | Importers (Sample) |
|---|---|---|---:|---:|---|
| `_omega` | `PyInit__omega` | `0x61b50` | 1 | 1 / 1 | `simulation.zip:omega` |
| `_areaops` | `PyInit__ops` | `0x62870` | 14 | 1 / 1 | `simulation.zip:areaops` |
| `_zone` | `PyInit__zone` | `0x673110` | 24 | 5 / 5 | `core.zip:sims4.common`, `simulation.zip:mtx`, `simulation.zip:services.__init__`, *(+2 more)* |
| `_lot` | `PyInit__lot` | `0x671860` | 1 | 1 / 1 | `simulation.zip:world.__init__` |
| `_commands` | `PyInit__commands` | `0x6764c0` | 7 | 1 / 1 | `core.zip:sims4.commands` |
| `_sim_irq` | `PyInit__sim_irq` | `0x76a70` | 1 | 1 / 1 | `core.zip:sims4.sim_irq_service` |
| `_net_proto2___python` | `init_net_proto2___python` | `0x408170` | 3 | 2 / 2 | `core.zip:google.protobuf.internal.cpp_message`, `core.zip:sims4.protocol_buffer_utils` |
| `_pythonutils` | `PyInit__pythonutils` | `0xac2a70` | 3 | 3 / 3 | `core.zip:pythonutils`, `core.zip:sims4.collections`, `core.zip:sims4.reload` |
| `_weakrefutils` | `PyInit__weakrefutils` | `0xac2190` | 1 | 3 / 3 | `simulation.zip:indexed_manager`, `simulation.zip:objects.proxy`, `simulation.zip:objects.system` |
| `_guid` | `PyInit__guid` | `0x58ba0` | 1 | 1 / 1 | `simulation.zip:id_generator` |
| `_hashutil` | `PyInit_HashModule` | `0xac2410` | 3 | 2 / 2 | `core.zip:sims4.hash_util`, `simulation.zip:zone_director` |
| `_collection_utils` | `PyInit__CollectionUtils` | `0xac2c60` | 1 | 1 / 1 | `simulation.zip:animation.asm` |
| `_sims4_collections` | `PyInit__Sims4Collections` | `0xac3410` | 1 | 35 / 35 | `core.zip:sims4.collections`, `core.zip:sims4.tuning.tunable`, `core.zip:singletons`, *(+32 more)* |
| `_common_types` | `PyInit__CommonTypes` | `0xac7e40` | 0 | 1 / 1 | `core.zip:sims4.common` |

- **`_omega`** (1 methods): `send`
- **`_areaops`** (14 methods): `op_request`, `op_profile_enable`, `op_profile_screen`, `op_profile_pbenable`, `op_profile_pbwrap`, `save_gsi`, `load_gsi`, `send_cohab_invitation`, `send_relationship_handshake`, `accept_invitation`, `reject_invitation`, `cancel_invitation`, `query_invitations`, `trigger_assert`
- **`_zone`** (24 methods): `add_sim`, `remove_sim`, `invite_sims_to_zone`, `has_entitlement`, `is_entitled_pack`, `is_installed_pack`, `is_available_pack`, `is_displayable`, `show_mtx_lock_icon`, `get_house_description_id`, `get_building_type`, `get_eco_footprint_value`, `get_rent`, `get_signed_lease_length`, `get_lot_description_id`, `get_world_description_id`, `get_world_id`, `get_world_and_lot_description_id_from_zone_id`, `get_is_eco_footprint_compatible_for_world_description`, `create_venue`, `get_hide_from_lot_picker`, `is_event_enabled`, `set_initial_unit_rent_prices`, `is_granted_or_non_account_reward_item`
- **`_lot`** (1 methods): `get_lot_id_from_instance_id`
- **`_commands`** (7 methods): `register`, `unregister`, `execute`, `describe`, `output`, `automation_output`, `client_cheat`
- **`_sim_irq`** (1 methods): `handle_sim_irq`
- **`_net_proto2___python`** (3 methods): `NewCMessage`, `NewCDescriptorPool`, `BuildFile`
- **`_pythonutils`** (3 methods): `set_function_closure`, `try_highwater_gc`, `change_gc_policy`
- **`_weakrefutils`** (1 methods): `clear_weak_refs`
- **`_guid`** (1 methods): `generate_s4guid`
- **`_hashutil`** (3 methods): `hash32`, `hash64`, `unhash64`
- **`_collection_utils`** (1 methods): `dictionary_intersection_values_match`
- **`_sims4_collections`** (1 methods): `dictionary_intersection_values_match`

### Spatial, Pathing, Geometry & Placement

| Python Module | Export | RVA | Methods | PyMods / Sites | Importers (Sample) |
|---|---|---|---:|---:|---|
| `_math` | `PyInit__math` | `0xab5750` | 2 | 40 / 42 | `core.zip:native.animation.__init__`, `core.zip:native.animation.arb`, `core.zip:sims4.math`, *(+37 more)* |
| `_geometry` | `PyInit__geometry` | `0x56ae80` | 5 | 1 / 1 | `core.zip:sims4.geometry` |
| `_pathing` | `PyInit__pathing` | `0x64b9e0` | 55 | 2 / 2 | `core.zip:native.routing.connectivity`, `simulation.zip:routing.__init__` |
| `_placement` | `PyInit__placement` | `0xd88f0` | 18 | 1 / 1 | `simulation.zip:placement` |
| `_terrain` | `PyInit__terrain` | `0x66f9b0` | 12 | 1 / 1 | `simulation.zip:terrain` |
| `_footprints` | `PyInit__footprints` | `0x6764e0` | 0 | 1 / 1 | `core.zip:sims4.geometry` |
| `_line_of_sight` | `PyInit__LineOfSight` | `0xac7de0` | 0 | 1 / 1 | `simulation.zip:objects.components.line_of_sight_component` |

- **`_math`** (2 methods): `minimum_distance`, `mod_2pi`
- **`_geometry`** (5 methods): `find_intersection_points`, `generate_circle_constraint`, `generate_cone_constraint`, `angular_weighted_average`, `interval_from_facing_angle`
- **`_pathing`** (55 methods): `get_walkstyle_info`, `get_walkstyle_info_full`, `has_walkstyle_info`, `get_walkstyle_hash_from_resource`, `get_walkstyle_name_from_resource`, `get_walkstyle_property`, `planner_build_id`, `planner_build_record`, `flush_planner`, `add_fence`, `get_last_fence`, `get_world_size`, `get_world_bounds`, `is_position_in_world_bounds`, `is_position_in_surface_bounds`, `get_world_center`, `get_floor_to_ceiling_distance_at_location`, `invalidate_navmesh`, `add_footprint`, `remove_footprint`, `invalidate_footprint`, `get_footprint_polys`, `test_point_placement_in_navmesh`, `test_polygon_placement_in_navmesh`, `test_connectivity_pt_pt`, `test_connectivity_permissions_for_handle`, `test_connectivity_batch`, `estimate_path_batch`, `estimate_distance_between_multiple_points`, `get_portals_in_connectivity_path`, `ray_test`, `ray_test_verbose`, `is_3d_point_indoors`, `add_portal`, `update_portal_cost`, `update_portal_usage_penalty`, `remove_portal`, `is_portal_valid`, `add_surface`, `remove_surface`, `get_stair_portals`, `get_ladder_levels_and_height`, `get_blocked_ladder_portals`, `get_default_traversal_cost`, `get_default_discouragement_cost`, `set_default_discouragement_cost`, `get_default_obstacle_cost`, `set_default_obstacle_cost`, `get_min_agent_radius`, `get_default_agent_radius`, `set_default_agent_radius`, `get_default_agent_extra_clearance_multiplier`, `set_default_agent_extra_clearance_multiplier`, `get_stair_portal_key_mask`, `get_actor_pitch_roll_at_location`
- **`_placement`** (18 methods): `test_object_placement`, `validate_sim_location`, `validate_los_source_location`, `surface_supports_object_placement`, `test_footprint_intersection`, `add_placement_footprint`, `remove_placement_footprint`, `get_sim_quadtree_for_zone`, `generate_routing_goals_for_polygon`, `get_placement_footprint_polygon`, `get_accurate_placement_footprint_polygon`, `get_placement_footprint_compound_polygon`, `get_placement_footprint_bounds`, `get_object_height`, `get_routing_footprint_polygon`, `get_object_surface_footprint_polygon`, `ray_intersects_placement_3d`, `has_object_surface_footprint`
- **`_terrain`** (12 methods): `get_size`, `get_bounds`, `is_position_in_bounds`, `get_center`, `get_lot_level_height`, `get_lot_level_height_and_surface_object`, `get_water_depth`, `adjust_locations_for_target_water_depth`, `adjust_locations_for_coastline`, `is_position_in_markup_region`, `get_snowmask_value`, `is_terrain_tag_at_position`

### Resources, Persistence & Tuning

| Python Module | Export | RVA | Methods | PyMods / Sites | Importers (Sample) |
|---|---|---|---:|---:|---|
| `_resourceman` | `PyInit__resourceman` | `0xabf200` | 15 | 4 / 5 | `core.zip:native.animation.__init__`, `core.zip:sims4.resources`, `simulation.zip:interactions.constraints`, *(+1 more)* |
| `_filemonitor` | `PyInit__filemonitor` | `0xac1c40` | 0 | 1 / 2 | `core.zip:sims4.filewatcher` |
| `_persistence_module` | `PyInit__PythonPersistenceModule` | `0x677040` | 1 | 1 / 1 | `simulation.zip:persistence_module` |
| `_persistence_primitives` | `PyInit__persistence_primitives` | `0xb7a040` | 1 | 1 / 1 | `simulation.zip:primitives.persistence_primitives` |
| `_tuning` | `PyInit__Tuning` | `0xac90a0` | 1 | 1 / 1 | `core.zip:sims4.tuning.merged_tuning_manager` |

- **`_resourceman`** (15 methods): `purge_cache`, `databases`, `make_resource_hot_swappable`, `load`, `get_name_from_key`, `get_normalized_key`, `does_key_exist`, `list`, `list_local`, `register_change_notification`, `unregister_change_notification`, `release_preload_buffers`, `python_telemetry_event`, `register_pack_hotload_request_callback`, `register_pack_hotload_callback`
- **`_persistence_module`** (1 methods): `run_persistence_operation`
- **`_persistence_primitives`** (1 methods): `factory`
- **`_tuning`** (1 methods): `is_binary_merged_tuning`

### Gameplay Subsystems (CAS, BuildBuy, Animation, Kingdom, Social)

| Python Module | Export | RVA | Methods | PyMods / Sites | Importers (Sample) |
|---|---|---|---:|---:|---|
| `_buildbuy` | `PyInit__buildbuy` | `0x52880` | 93 | 1 / 1 | `simulation.zip:build_buy` |
| `_cas` | `PyInit__CAS` | `0x66c940` | 35 | 1 / 1 | `simulation.zip:cas.cas` |
| `_animation` | `PyInit___animation` | `0x7ac3a0` | 7 | 6 / 21 | `core.zip:native.animation.__init__`, `core.zip:native.animation.arb`, `core.zip:sims4.math`, *(+3 more)* |
| `_kingdom` | `PyInit__kingdom` | `0x675be0` | 3 | 1 / 1 | `simulation.zip:kingdom.kingdom` |
| `_profanity_filter` | `PyInit__ProfanityFilter` | `0xac81d0` | 2 | 2 / 2 | `simulation.zip:profanity`, `simulation.zip:server_commands.profanity_filter_commands` |

- **`_buildbuy`** (93 methods): `get_wall_contours`, `add_object_to_buildbuy_system`, `remove_object_from_buildbuy_system`, `invalidate_object_location`, `get_stair_count`, `get_portal_height_offset_threshold`, `update_object_attributes`, `test_location_for_object`, `has_floor_at_location`, `is_location_outside`, `get_block_id`, `get_room_id`, `get_pond_id`, `get_pool_edges`, `get_pond_edges`, `get_pond_contours_for_wading_depth`, `get_all_block_polygons`, `generate_lot_waypoints`, `is_location_pool`, `get_pool_polys`, `get_pool_size_at_location`, `get_location_plex_id`, `get_plex_outline`, `get_plex_tile_count`, `set_plex_visibility`, `is_location_natural_ground`, `get_object_slotset`, `get_object_decosize`, `get_object_has_tag`, `get_object_all_tags`, `get_object_or_style_has_tag`, `get_object_and_style_all_tags`, `register_on_build_buy_wall_update_callback`, `get_user_in_bb`, `init_bb_force_exit`, `bb_force_exit`, `get_object_placement_flags`, `get_object_buy_category_flags`, `get_vetted_object_defn_guid`, `get_object_catalog_name`, `get_object_catalog_description`, `get_object_is_deletable`, `get_object_can_depreciate`, `copy_objectdata_to_household_inventory`, `add_object_to_household_inventory`, `remove_object_from_household_inventory`, `has_any_objects_in_household_inventory`, `find_objects_in_household_inventory`, `object_exists_in_household_inventory`, `get_object_ids_in_household_inventory`, `get_object_data_in_household_inventory`, `is_household_inventory_available`, `get_household_inventory_value`, `get_current_venue`, `get_current_venue_config`, `get_current_venue_owner_id`, `update_gameplay_unlocked_products`, `has_floor_feature`, `set_floor_feature`, `get_floor_feature`, `begin_update_floor_features`, `end_update_floor_features`, `find_floor_feature`, `list_floor_features`, `scan_floor_features`, `get_variant_group_id`, `get_replacement_object`, `get_lowest_level_allowed`, `get_highest_level_allowed`, `get_object_pack_by_key`, `load_conditional_objects`, `reset_conditional_objects`, `mark_conditional_objects_loaded`, `set_client_conditional_layer_active`, `conditional_layer_destroyed`, `request_season_weather_interpolation`, `set_active_lot_decoration`, `get_active_lot_decoration`, `get_venue_tier`, `get_gig_objects_added`, `get_gig_objects_deleted`, `get_gig_tags_added`, `get_gig_tags_removed`, `get_gig_tag_changes`, `get_gig_start_tiles`, `get_gig_end_tiles`, `get_gig_tiles_changed`, `get_furnished_lot_value`, `disown_household_objects`, `clear_venue_owner`, `set_venue_owner_id`, `get_zones_cached_objects`, `has_zone_cached_objects`
- **`_cas`** (35 methods): `age_up_sim`, `get_buffs_from_part_ids`, `get_tags_from_outfit`, `generate_offspring`, `relgraph_cull`, `relgraph_set_edge`, `relgraph_get_genealogy`, `relgraph_set_marriage`, `relgraph_set_engagement`, `relgraph_set_steady`, `relgraph_add_child`, `relgraph_get`, `relgraph_set`, `generate_merged_outfit`, `is_duplicate_merged_outfit`, `generate_household`, `generate_random_siminfo`, `generate_occult_siminfo`, `is_online_entitled`, `apply_siminfo_override`, `randomize_part_color`, `set_caspart`, `change_bodytype_level`, `randomize_caspart`, `randomize_caspart_list`, `randomize_skintone_from_tags`, `get_caspart_bodytype`, `get_caspart_gender_compatible`, `remove_caspart`, `get_caspart_hide_occult_flags`, `revert_modifiers_override`, `dump_active_modifiers`, `get_catalog_casparts_by_bodytype`, `remove_caspart_by_bodytype`, `caspart_has_tag`
- **`_animation`** (7 methods): `get_initial_offset_for_clip`, `get_joint_transform_from_rig`, `get_joint_name_for_hash_from_rig`, `get_joint_name_for_index_from_rig`, `get_mirrored_joint_name_hash`, `update_post_condition_arb`, `enable_native_reaction_event_handling`
- **`_kingdom`** (3 methods): `refresh_sims`, `sim_rejoined`, `sim_death_or_abdicate`
- **`_profanity_filter`** (2 methods): `scan`, `check`

### Debug, Telemetry & Profiling

| Python Module | Export | RVA | Methods | PyMods / Sites | Importers (Sample) |
|---|---|---|---:|---:|---|
| `_trace` | `PyInit__trace` | `0xabb730` | 9 | 3 / 3 | `core.zip:api_config`, `core.zip:sims4.console_colors`, `core.zip:sims4.log` |
| `_profiler` | `PyInit__Profiler` | `0xac2600` | 5 | 1 / 1 | `core.zip:sims4.profiler` |
| `_profile` | `PyInit__profile` | `0x284e0` | 4 | 2 / 2 | `simulation.zip:__hooks__`, `simulation.zip:server_commands.perf_test_commands` |
| `_perf_api` | `PyInit__perf_api` | `0x6a150` | 4 | 1 / 3 | `core.zip:native.performance.counters` |
| `_debugvis` | `PyInit__debugvis` | `0x58ae0` | 1 | 1 / 1 | `simulation.zip:debugvis` |
| `_telemetry` | `PyInit__telemetry` | `0x90660` | 1 | 1 / 1 | `core.zip:sims4.telemetry` |

- **`_trace`** (9 methods): `config`, `reset`, `set_level`, `should_trace`, `trace`, `show_sim_error`, `prod_trace`, `set_color`, `log_exception`
- **`_profiler`** (5 methods): `begin`, `end`, `begin_scope`, `end_scope`, `flush`
- **`_profile`** (4 methods): `manitude_test_function`, `no_op_function`, `print_object_ref`, `notify_gc_function`
- **`_perf_api`** (4 methods): `rename`, `set_counter`, `add_counter`, `subtract_counter`
- **`_debugvis`** (1 methods): `get_layer`
- **`_telemetry`** (1 methods): `log_event`

### Zero Python Imports (Internal / Legacy / Remnants)

| Python Module | Export | RVA | Methods | PyMods / Sites | Importers (Sample) |
|---|---|---|---:|---:|---|
| `_action_primitive` | `PyInit__action_primitive` | `0x606030` | 1 | 0 / 0 | *(none)* |
| `_mdz` | `PyInit__mdz` | `0x61890` | 1 | 0 / 0 | *(none)* |
| `_primitive` | `PyInit__primitive` | `0x6044e0` | 0 | 0 / 0 | *(none)* |
| `_social_module` | `PyInit__social` | `0x76d70` | 1 | 0 / 0 | *(none)* |

- **`_action_primitive`** (1 methods): `factory`
- **`_mdz`** (1 methods): `get_zone_by_session_id`
- **`_social_module`** (1 methods): `post_wall`

---

## 5. Key Takeaways for OpenTS4-RS
- **Smallest critical-path host↔Python bridge:** `_omega.send`, `_areaops` (`14` methods), `_zone` (`24`), `_lot` (`1`), `_resourceman` (`15`), `_persistence_module` (`1`), `_persistence_primitives` (`1`), `_net_proto2___python` (`3`), `_hashutil` (`3`), `_guid` (`1`).
- **Largest C++ surface areas (by method count):** `_buildbuy` (`93`), `_pathing` (`55`), `_cas` (`35`), `_zone` (`24`), `_placement` (`18`), `_resourceman` (`15`), `_areaops` (`14`), `_terrain` (`12`).
- **Zero-import exports (4):** `_action_primitive` (`factory`), `_mdz` (`get_zone_by_session_id`), `_primitive` *(type-only)*, and `_social_module` (`post_wall`) have **0** static `IMPORT_NAME` sites in `base.zip`, `core.zip`, or `simulation.zip` — likely legacy/internal/host-injected.
- **Type-only modules (0 module-level methods):** `_common_types`, `_filemonitor`, `_footprints`, `_line_of_sight`, `_primitive` expose native Python *types* registered directly via `PyModule_AddObject` inside `PyInit_*` rather than `PyMethodDef[]`.
- **Duplicate helper:** Both `_collection_utils` and `_sims4_collections` expose `dictionary_intersection_values_match`.
- **Non-existent names (do NOT stub):** Live runtime probing ([live_probe_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/live_probe_1_130_87.md)) confirmed that `_cmsg` and `_routing` do **not** exist in either `Simulation_x64.dll` or macOS `Simulation.dylib` (`ModuleNotFoundError` at runtime).
