# Native Module Call-Site Signatures & Host C ABI (Patch `1.130.87`)

Read-only Python 3.7 bytecode analysis of all `3,266` `.pyc` modules across `base.zip`, `core.zip`, and `simulation.zip`, mapping every direct and wrapper-module call site into The Sims 4's five largest native C++ modules (`225` methods, `696` total call sites) plus the 6-export host C ABI.

**Tool:** [inspect_native_signatures.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_native_signatures.py) (strictly read-only)
**Cross-refs:** [simulation_native_modules.md](file:///Users/kyle/OpenTS4-RS/research/simulation_native_modules.md) · [client_host_executables.md](file:///Users/kyle/OpenTS4-RS/research/client_host_executables.md)

---

## 1. Summary & Hotspots

| Module | Methods | Total Call Sites | `0`-Site Exports | Top Hotspots |
|---|---:|---:|---:|---|
| **`_buildbuy`** | `93` | `351` | `5` | `get_current_venue` (54), `get_block_id` (17), `is_location_pool` (14) |
| **`_pathing`** | `55` | `135` | `7` | `test_connectivity_pt_pt` (16), `test_connectivity_permissions_for_handle` (10), `get_default_agent_radius` (9) |
| **`_cas`** | `35` | `73` | `1` | `get_caspart_bodytype` (11), `get_tags_from_outfit` (6), `apply_siminfo_override` (5) |
| **`_zone`** | `24` | `91` | `3` | `is_available_pack` (20), `get_world_description_id` (15), `is_granted_or_non_account_reward_item` (10) |
| **`_placement`** | `18` | `46` | `2` | `get_placement_footprint_compound_polygon` (8), `ray_intersects_placement_3d` (5), `remove_placement_footprint` (4) |

### All `18` Unused (`0`-Call-Site) Exported Methods
These are exported by `Simulation_x64.dll` but had **0** static call sites across `base.zip`, `core.zip`, and `simulation.zip` (either client-only C++, legacy remnants, or debug hooks — low priority to stub):
- **`_buildbuy` (5):** `register_on_build_buy_wall_update_callback`, `reset_conditional_objects`, `get_gig_start_tiles`, `get_gig_end_tiles`, `get_gig_tiles_changed`
- **`_pathing` (7):** `get_floor_to_ceiling_distance_at_location`, `update_portal_usage_penalty`, `add_surface`, `remove_surface`, `set_default_discouragement_cost`, `set_default_obstacle_cost`, `set_default_agent_radius`
- **`_cas` (1):** `relgraph_set_steady`
- **`_zone` (3):** `is_entitled_pack`, `is_installed_pack`, `create_venue`
- **`_placement` (2):** `test_object_placement`, `test_footprint_intersection`

### Notable Tuple-Unpack / Keyword-Arg Contracts
- **Tuple unpacks:** `_buildbuy.test_location_for_object` → tuple[2], `_pathing.get_walkstyle_info` → tuple[2], `_pathing.ray_test_verbose` → tuple[2], `_pathing.get_ladder_levels_and_height` → tuple[3], `_zone.get_world_and_lot_description_id_from_zone_id` → tuple[2], `_placement.get_placement_footprint_bounds` → tuple[2]
- **Keyword-arg call sites:** `_buildbuy.remove_object_from_household_inventory` (2+update_funds), `_buildbuy.get_current_venue` (1+allow_ineligible), `_pathing.test_connectivity_pt_pt` (3+ignore_objects; 1+routing_surface; 2+routing_surface), `_pathing.test_connectivity_batch` (2+allow_permissive_connections; 2+routing_context,compute_cost; 2+routing_context,allow_permissive_connections), `_pathing.estimate_path_batch` (2+routing_context; 2+routing_context,allow_permissive_connections,ignore_objects), `_pathing.ray_test_verbose` (3+return_object_id), `_cas.generate_household` (0+sim_creation_dictionaries,household_name,generate_deterministic_sim,generate_all_cas_outfits), `_cas.set_caspart` (7+remove_conflicting), `_placement.generate_routing_goals_for_polygon` (5+flush_planner,los_reference_pt,max_points,ignore_outer_penalty_amount,single_goal_only,los_routing_context,all_blocking_edges_block_los,provided_points,min_water_depth,max_water_depth,min_pond_water_depth,max_pond_water_depth,terrain_tags)

---

## 2. 6-Export Host ↔ Simulation C ABI

Both `TS4_x64.exe` and macOS `The Sims 4` dynamically load `Simulation_x64.dll` / `Simulation.dylib` and bind the exact same 6 C exports (see RVAs in [simulation_native_modules.md](file:///Users/kyle/OpenTS4-RS/research/simulation_native_modules.md) and host strings in [client_host_executables.md](file:///Users/kyle/OpenTS4-RS/research/client_host_executables.md)):

| Step | Export | RVA (`Simulation_x64.dll`) | Role / Inferred Parameter Contract |
|---:|---|---|---|
| `1` | `SetTelemetryTrampolineFunctions` | `0xd2f30` | Registers host telemetry callback table before simulation startup |
| `2` | `load` | `0x2bca0` | Simulation library load/bootstrap entry (binds engine services & interfaces) |
| `3` | `dllInit` | `0x2bc00` | Initializes embedded CPython 3.7 runtime, registers 41 built-in modules, starts simulation loop |
| `4` | `dllSetAutosaving` | `0x2bc60` | Sets autosave flag/state (`bool`) from client host |
| `5` | `dllGetAutosaving` | `0x2bbf0` | Queries current autosave flag/state (`bool`) |
| `6` | `dllShutdown` | `0x2bc70` | Clean teardown of simulation state and embedded Python interpreter |

---

## 3. `_buildbuy` (`93` Methods, `351` Call Sites)

| Method | Sites | Access | Inferred Signature | Return Shape | Example Caller |
|---|---:|---|---|---|---|
| `get_current_venue` | `54` | `read` | `pos(1/0), kw[1+allow_ineligible]` | `value(29), var(25)` | `sim:build_buy::get_current_venue` |
| `get_block_id` | `17` | `read` | `pos(0/3)` | `value(8), var(5)` | `sim:build_buy::<module>` |
| `is_location_pool` | `14` | `read` | `pos(2/0)` | `bool(11), value(2)` | `sim:build_buy::is_location_pool` |
| `get_pond_id` | `13` | `read` | `pos(1/3/0)` | `value(10), var(3)` | `sim:build_buy::get_pond_id` |
| `is_location_outside` | `10` | `read` | `pos(2/0)` | `value(3), bool(3)` | `sim:build_buy::is_location_outside` |
| `get_object_placement_flags` | `9` | `read` | `pos(1/*ex)` | `value(5), var(4)` | `sim:build_buy::get_object_placement_flags` |
| `get_vetted_object_defn_guid` | `9` | `read` | `pos(2/0)` | `var(8), value(1)` | `sim:build_buy::get_vetted_object_defn_guid` |
| `get_object_ids_in_household_inventory` | `8` | `read` | `pos(1)` | `var(5), value(2)` | `sim:build_buy::get_object_ids_in_household_inventory` |
| `has_floor_at_location` | `8` | `read` | `pos(2/0)` | `bool(6), value(2)` | `sim:build_buy::has_floor_at_location` |
| `is_location_natural_ground` | `8` | `read` | `pos(2/0)` | `bool(4), value(2)` | `sim:build_buy::is_location_natural_ground` |
| `remove_object_from_household_inventory` | `8` | `mutate` | `pos(2/5), kw[2+update_funds]` | `ignored(5), var(2)` | `sim:build_buy::remove_object_from_household_inventory` |
| `get_location_plex_id` | `7` | `read` | `pos(2/0)` | `var(6), value(1)` | `sim:build_buy::get_location_plex_id` |
| `get_object_all_tags` | `7` | `read` | `pos(1)` | `value(3), var(3)` | `sim:build_buy::<module>` |
| `list_floor_features` | `7` | `read` | `pos(1/0)` | `var(5), value(1)` | `sim:build_buy::list_floor_features` |
| `find_objects_in_household_inventory` | `6` | `read` | `pos(2/1)` | `var(3), value(2)` | `sim:build_buy::find_objects_in_household_inventory` |
| `get_object_has_tag` | `6` | `read` | `pos(2)` | `bool(5), ref(1)` | `sim:build_buy::<module>` |
| `get_zones_cached_objects` | `6` | `read` | `pos(1)` | `var(3), value(2)` | `sim:build_buy::<module>` |
| `is_household_inventory_available` | `6` | `read` | `pos(1)` | `bool(3), ref(1)` | `sim:build_buy::<module>` |
| `get_gig_objects_added` | `5` | `read` | `pos(1)` | `var(2), value(2)` | `sim:build_buy::<module>` |
| `get_object_catalog_name` | `5` | `read` | `pos(1)` | `var(3), ref(1)` | `sim:build_buy::<module>` |
| `get_object_pack_by_key` | `5` | `read` | `pos(3)` | `value(2), var(2)` | `sim:build_buy::<module>` |
| `set_plex_visibility` | `5` | `mutate` | `pos(2/0)` | `ignored(4), value(1)` | `sim:build_buy::set_plex_visibility` |
| `copy_objectdata_to_household_inventory` | `4` | `mutate` | `pos(2/5)` | `ignored(2), bool(1)` | `sim:build_buy::copy_objectdata_to_household_inventory` |
| `get_object_data_in_household_inventory` | `4` | `read` | `pos(2)` | `var(4)` | `sim:build_buy::get_object_data_from_household_inventory` |
| `get_room_id` | `4` | `read` | `pos(3)` | `var(3), ref(1)` | `sim:build_buy::<module>` |
| `set_floor_feature` | `4` | `mutate` | `pos(5)` | `ref(1), returned(1)` | `sim:build_buy::<module>` |
| `clear_venue_owner` | `3` | `mutate` | `pos(0/2)` | `value(2), returned(1)` | `sim:build_buy::clear_venue_owner` |
| `get_all_block_polygons` | `3` | `read` | `pos(1/0)` | `value(3)` | `sim:build_buy::get_all_block_polygons` |
| `get_current_venue_config` | `3` | `read` | `pos(0)` | `value(2), ref(1)` | `sim:build_buy::<module>` |
| `get_lowest_level_allowed` | `3` | `read` | `pos(0)` | `value(2), ref(1)` | `sim:build_buy::<module>` |
| `get_object_slotset` | `3` | `read` | `pos(1)` | `var(2), ref(1)` | `sim:build_buy::<module>` |
| `get_portal_height_offset_threshold` | `3` | `read` | `pos(0)` | `value(2), returned(1)` | `sim:build_buy::get_portal_height_offset_threshold` |
| `get_replacement_object` | `3` | `read` | `pos(0)` | `value(2), ref(1)` | `sim:build_buy::<module>` |
| `get_variant_group_id` | `3` | `read` | `pos(1)` | `var(2), ref(1)` | `sim:build_buy::<module>` |
| `get_venue_tier` | `3` | `read` | `pos(1)` | `var(2), ref(1)` | `sim:build_buy::<module>` |
| `mark_conditional_objects_loaded` | `3` | `mutate` | `pos(3)` | `ignored(2), ref(1)` | `sim:build_buy::<module>` |
| `object_exists_in_household_inventory` | `3` | `read` | `pos(2)` | `returned(1), bool(1)` | `sim:build_buy::object_exists_in_household_inventory` |
| `remove_object_from_buildbuy_system` | `3` | `mutate` | `pos(1/0)` | `ignored(2), value(1)` | `sim:build_buy::remove_object_from_buildbuy_system` |
| `set_venue_owner_id` | `3` | `mutate` | `pos(2)` | `ignored(2), returned(1)` | `sim:build_buy::set_venue_owner_id` |
| `test_location_for_object` | `3` | `read` | `pos(4)` | `tuple[2](2), ref(1)` | `sim:build_buy::<module>` |
| `add_object_to_buildbuy_system` | `2` | `mutate` | `pos(0/1)` | `value(1), ignored(1)` | `sim:build_buy::add_object_to_buildbuy_system` |
| `find_floor_feature` | `2` | `read` | `pos(5)` | `ref(1), bool(1)` | `sim:build_buy::<module>` |
| `generate_lot_waypoints` | `2` | `mutate` | `pos(8/0)` | `returned(1), value(1)` | `sim:build_buy::generate_lot_waypoints` |
| `get_current_venue_owner_id` | `2` | `read` | `pos(1)` | `ref(1), var(1)` | `sim:build_buy::<module>` |
| `get_gig_objects_deleted` | `2` | `read` | `pos(1)` | `ref(1), value(1)` | `sim:build_buy::<module>` |
| `get_gig_tag_changes` | `2` | `read` | `pos(1)` | `ref(1), var(1)` | `sim:build_buy::<module>` |
| `get_highest_level_allowed` | `2` | `read` | `pos(0)` | `ref(1), value(1)` | `sim:build_buy::<module>` |
| `get_household_inventory_value` | `2` | `read` | `pos(1)` | `ref(1), var(1)` | `sim:build_buy::<module>` |
| `get_object_and_style_all_tags` | `2` | `read` | `pos(1)` | `ref(1), var(1)` | `sim:build_buy::<module>` |
| `get_object_decosize` | `2` | `read` | `pos(1)` | `ref(1), returned(1)` | `sim:build_buy::<module>` |
| `get_plex_outline` | `2` | `read` | `pos(0/2)` | `value(1), var(1)` | `sim:build_buy::get_plex_outline` |
| `get_plex_tile_count` | `2` | `read` | `pos(3)` | `returned(1), var(1)` | `sim:build_buy::get_plex_tile_count` |
| `get_pond_contours_for_wading_depth` | `2` | `read` | `pos(4)` | `var(2)` | `sim:build_buy::get_pond_contours_for_wading_depth` |
| `get_pond_edges` | `2` | `read` | `pos(0/1)` | `value(1), var(1)` | `sim:build_buy::get_pond_edges` |
| `get_pool_edges` | `2` | `read` | `pos(0)` | `value(1), var(1)` | `sim:build_buy::get_pool_edges` |
| `get_pool_polys` | `2` | `read` | `pos(0/2)` | `value(1), var(1)` | `sim:build_buy::get_pool_polys` |
| `get_pool_size_at_location` | `2` | `read` | `pos(0/2)` | `value(1), var(1)` | `sim:build_buy::get_pool_size_at_location` |
| `get_stair_count` | `2` | `read` | `pos(0/1)` | `value(1), returned(1)` | `sim:build_buy::get_stair_count` |
| `get_wall_contours` | `2` | `read` | `pos(4)` | `ref(1), value(1)` | `sim:build_buy::<module>` |
| `has_zone_cached_objects` | `2` | `read` | `pos(2)` | `ref(1), value(1)` | `sim:build_buy::<module>` |
| `request_season_weather_interpolation` | `2` | `mutate` | `pos(0)` | `ref(1), value(1)` | `sim:build_buy::<module>` |
| `set_active_lot_decoration` | `2` | `mutate` | `pos(6)` | `ref(1), returned(1)` | `sim:build_buy::<module>` |
| `add_object_to_household_inventory` | `1` | `mutate` | `pos(6)` | `ignored(1)` | `sim:build_buy::move_object_to_household_inventory` |
| `bb_force_exit` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `begin_update_floor_features` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `conditional_layer_destroyed` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `disown_household_objects` | `1` | `mutate` | `pos(2)` | `returned(1)` | `sim:build_buy::disown_household_objects` |
| `end_update_floor_features` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `get_active_lot_decoration` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `get_floor_feature` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `get_furnished_lot_value` | `1` | `read` | `pos(2)` | `returned(1)` | `sim:build_buy::get_lot_value` |
| `get_gig_tags_added` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `get_gig_tags_removed` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `get_object_buy_category_flags` | `1` | `read` | `pos(*ex)` | `value(1)` | `sim:build_buy::get_object_buy_category_flags` |
| `get_object_can_depreciate` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `get_object_catalog_description` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `get_object_is_deletable` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `get_object_or_style_has_tag` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `get_user_in_bb` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `has_any_objects_in_household_inventory` | `1` | `read` | `pos(4)` | `ignored(1)` | `sim:build_buy::has_any_objects_in_household_inventory` |
| `has_floor_feature` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `init_bb_force_exit` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `invalidate_object_location` | `1` | `mutate` | `pos(0)` | `value(1)` | `sim:build_buy::invalidate_object_location` |
| `load_conditional_objects` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `scan_floor_features` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `set_client_conditional_layer_active` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `update_gameplay_unlocked_products` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `update_object_attributes` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:build_buy::<module>` |
| `get_gig_end_tiles` | `0` | `read` | `ref/wrapper` | `-` | *(none)* |
| `get_gig_start_tiles` | `0` | `read` | `ref/wrapper` | `-` | *(none)* |
| `get_gig_tiles_changed` | `0` | `read` | `ref/wrapper` | `-` | *(none)* |
| `register_on_build_buy_wall_update_callback` | `0` | `mutate` | `ref/wrapper` | `-` | *(none)* |
| `reset_conditional_objects` | `0` | `mutate` | `ref/wrapper` | `-` | *(none)* |

## 4. `_pathing` (`55` Methods, `135` Call Sites)

| Method | Sites | Access | Inferred Signature | Return Shape | Example Caller |
|---|---:|---|---|---|---|
| `test_connectivity_pt_pt` | `16` | `read` | `pos(3), kw[3+ignore_objects; 1+routing_surface]` | `bool(7), value(6)` | `sim:interactions/utils/routing::PlanRoute._run_gen` |
| `test_connectivity_permissions_for_handle` | `10` | `read` | `pos(1/2/3)` | `value(7), bool(2)` | `sim:interactions/go_here_test::go_here_test` |
| `get_default_agent_radius` | `9` | `read` | `pos(0)` | `value(6), var(1)` | `sim:placement::_get_nearby_items_gen` |
| `test_connectivity_batch` | `7` | `read` | `pos(7/0), kw[2+allow_permissive_connections; 2+routing_context,compute_cost]` | `var(5), returned(1)` | `sim:zone_director::CreateRandomObjectSetup.apply` |
| `test_point_placement_in_navmesh` | `6` | `read` | `pos(0/2/1)` | `value(4), ref(1)` | `sim:objects/pools/pond::Pond.get_wading_contour_cluster_polygons` |
| `estimate_path_batch` | `5` | `read` | `pos(6), kw[2+routing_context; 2+routing_context,allow_permissive_connections,ignore_objects]` | `var(4), returned(1)` | `sim:objects/doors/door_service::DoorService._get_door_connections_from_arrival` |
| `get_default_discouragement_cost` | `4` | `read` | `pos(0)` | `value(2), var(1)` | `sim:interactions/privacy::Privacy` |
| `add_fence` | `3` | `mutate` | `pos(1)` | `ignored(2), ref(1)` | `sim:build_buy::c_api_buildbuy_session_end` |
| `flush_planner` | `3` | `mutate` | `pos(1)` | `ignored(2), ref(1)` | `sim:build_buy::c_api_buildbuy_session_end` |
| `get_footprint_polys` | `3` | `read` | `pos(1)` | `value(2), ref(1)` | `sim:objects/components/footprint_component::HasFootprintComponent.get_polygon_from_footprint_name_hashes` |
| `get_ladder_levels_and_height` | `3` | `read` | `pos(2)` | `tuple[3](2), ref(1)` | `sim:routing/__init__::<module>` |
| `get_stair_portal_key_mask` | `3` | `read` | `pos(2)` | `var(2), ref(1)` | `sim:routing/__init__::<module>` |
| `get_walkstyle_info_full` | `3` | `read` | `pos(4)` | `var(2), ref(1)` | `sim:routing/__init__::<module>` |
| `ray_test` | `3` | `read` | `pos(0/3)` | `value(2), ref(1)` | `sim:objects/script_object::ScriptObject.check_line_of_sight` |
| `remove_portal` | `3` | `mutate` | `pos(1)` | `ignored(2), ref(1)` | `sim:routing/__init__::<module>` |
| `test_polygon_placement_in_navmesh` | `3` | `read` | `pos(2)` | `value(1), bool(1)` | `sim:interactions/utils/routing::FollowPath.choose_cancellation_time` |
| `add_footprint` | `2` | `mutate` | `pos(3)` | `var(1), ref(1)` | `sim:objects/components/footprint_component::FootprintComponent.update_footprint` |
| `add_portal` | `2` | `mutate` | `pos(10)` | `ref(1), var(1)` | `sim:routing/__init__::<module>` |
| `estimate_distance_between_multiple_points` | `2` | `read` | `pos(4)` | `var(1), returned(1)` | `sim:primitives/routing_utils::estimate_distance_between_multiple_points` |
| `get_actor_pitch_roll_at_location` | `2` | `read` | `pos(0)` | `bool(1), ref(1)` | `sim:postures/posture::Posture.maybe_calculate_pitch` |
| `get_blocked_ladder_portals` | `2` | `read` | `pos(2)` | `ref(1), returned(1)` | `sim:routing/__init__::<module>` |
| `get_default_obstacle_cost` | `2` | `read` | `pos(0)` | `value(1), ref(1)` | `sim:interactions/jog_interaction::WaypointInteraction._do_route_to_constraint_gen` |
| `get_last_fence` | `2` | `read` | `pos(0)` | `var(1), ref(1)` | `sim:zone_spin_up_service::_WaitForNavmeshState.on_update` |
| `get_stair_portals` | `2` | `read` | `pos(2)` | `ref(1), var(1)` | `sim:routing/__init__::<module>` |
| `get_walkstyle_hash_from_resource` | `2` | `read` | `pos(1)` | `ref(1), var(1)` | `sim:routing/__init__::<module>` |
| `get_walkstyle_info` | `2` | `read` | `pos(4)` | `ref(1), tuple[2](1)` | `sim:routing/__init__::<module>` |
| `get_walkstyle_name_from_resource` | `2` | `read` | `pos(1)` | `ref(1), var(1)` | `sim:routing/__init__::<module>` |
| `get_walkstyle_property` | `2` | `read` | `pos(5)` | `ref(1), var(1)` | `sim:routing/__init__::<module>` |
| `has_walkstyle_info` | `2` | `read` | `pos(0)` | `value(1), ref(1)` | `sim:objects/components/routing_component::RoutingComponent.request_walkstyle` |
| `invalidate_footprint` | `2` | `mutate` | `pos(2)` | `ignored(1), ref(1)` | `sim:objects/components/footprint_component::FootprintComponent.update_footprint` |
| `is_portal_valid` | `2` | `read` | `pos(2)` | `bool(1), ref(1)` | `sim:interactions/utils/routing::FollowPath.is_traversing_invalid_portal` |
| `planner_build_id` | `2` | `read` | `pos(0)` | `ref(1), value(1)` | `sim:routing/__init__::<module>` |
| `planner_build_record` | `2` | `read` | `pos(1)` | `var(1), ref(1)` | `sim:gsi_handlers/routing_handlers::archive_build` |
| `ray_test_verbose` | `2` | `read` | `kw[3+return_object_id]` | `tuple[2](1), ref(1)` | `sim:objects/script_object::ScriptObject.check_line_of_sight` |
| `remove_footprint` | `2` | `mutate` | `pos(1)` | `ignored(1), ref(1)` | `sim:objects/components/footprint_component::FootprintComponent.update_footprint` |
| `get_default_agent_extra_clearance_multiplier` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:routing/__init__::<module>` |
| `get_default_traversal_cost` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:routing/__init__::<module>` |
| `get_min_agent_radius` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:routing/__init__::<module>` |
| `get_portals_in_connectivity_path` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:routing/__init__::<module>` |
| `get_world_bounds` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:routing/__init__::<module>` |
| `get_world_center` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:routing/__init__::<module>` |
| `get_world_size` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:routing/__init__::<module>` |
| `invalidate_navmesh` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:routing/__init__::<module>` |
| `is_3d_point_indoors` | `1` | `read` | `pos(1)` | `returned(1)` | `sim:routing/__init__::is_location_in_building` |
| `is_position_in_surface_bounds` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:routing/__init__::<module>` |
| `is_position_in_world_bounds` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:routing/__init__::<module>` |
| `set_default_agent_extra_clearance_multiplier` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:routing/__init__::<module>` |
| `update_portal_cost` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:routing/__init__::<module>` |
| `add_surface` | `0` | `mutate` | `ref/wrapper` | `-` | *(none)* |
| `get_floor_to_ceiling_distance_at_location` | `0` | `read` | `ref/wrapper` | `-` | *(none)* |
| `remove_surface` | `0` | `mutate` | `ref/wrapper` | `-` | *(none)* |
| `set_default_agent_radius` | `0` | `mutate` | `ref/wrapper` | `-` | *(none)* |
| `set_default_discouragement_cost` | `0` | `mutate` | `ref/wrapper` | `-` | *(none)* |
| `set_default_obstacle_cost` | `0` | `mutate` | `ref/wrapper` | `-` | *(none)* |
| `update_portal_usage_penalty` | `0` | `mutate` | `ref/wrapper` | `-` | *(none)* |

## 5. `_cas` (`35` Methods, `73` Call Sites)

| Method | Sites | Access | Inferred Signature | Return Shape | Example Caller |
|---|---:|---|---|---|---|
| `get_caspart_bodytype` | `11` | `read` | `pos(1)` | `var(6), value(4)` | `sim:cas/cas::<module>` |
| `get_tags_from_outfit` | `6` | `read` | `pos(3/0)` | `var(3), value(2)` | `sim:cas/cas::<module>` |
| `apply_siminfo_override` | `5` | `mutate` | `pos(1/4)` | `value(2), ignored(2)` | `sim:buffs/appearance_modifier/appearance_tracker::AppearanceTracker._apply_sim_info_override` |
| `set_caspart` | `4` | `mutate` | `pos(8), kw[7+remove_conflicting]` | `ref(2), bool(2)` | `sim:buffs/appearance_modifier/appearance_modifier::AppearanceModifier.SetCASPart.modify_sim_info` |
| `generate_random_siminfo` | `3` | `mutate` | `pos(1)` | `ignored(2), ref(1)` | `sim:adoption/adoption_service::AdoptionService.add_sim_info` |
| `relgraph_cull` | `3` | `mutate` | `pos(1/2)` | `ignored(2), ref(1)` | `sim:cas/cas::<module>` |
| `change_bodytype_level` | `2` | `mutate` | `pos(2)` | `ref(1), ignored(1)` | `sim:cas/cas::<module>` |
| `generate_household` | `2` | `mutate` | `kw[0+sim_creation_dictionaries,household_name,generate_deterministic_sim,generate_all_cas_outfits]` | `ref(1), var(1)` | `sim:cas/cas::<module>` |
| `generate_occult_siminfo` | `2` | `mutate` | `pos(3)` | `ref(1), ignored(1)` | `sim:cas/cas::<module>` |
| `get_catalog_casparts_by_bodytype` | `2` | `read` | `pos(1)` | `ref(1), value(1)` | `sim:cas/cas::<module>` |
| `is_online_entitled` | `2` | `read` | `pos(0)` | `ref(1), bool(1)` | `sim:cas/cas::<module>` |
| `randomize_caspart_list` | `2` | `mutate` | `pos(1)` | `ref(1), value(1)` | `sim:cas/cas::<module>` |
| `relgraph_add_child` | `2` | `mutate` | `pos(3)` | `ref(1), ignored(1)` | `sim:cas/cas::<module>` |
| `relgraph_get` | `2` | `read` | `pos(0)` | `ref(1), returned(1)` | `sim:cas/cas::<module>` |
| `relgraph_get_genealogy` | `2` | `read` | `pos(1)` | `ref(1), ignored(1)` | `sim:cas/cas::<module>` |
| `relgraph_set` | `2` | `mutate` | `pos(1)` | `ref(1), ignored(1)` | `sim:cas/cas::<module>` |
| `relgraph_set_edge` | `2` | `mutate` | `pos(3)` | `ref(1), ignored(1)` | `sim:cas/cas::<module>` |
| `relgraph_set_engagement` | `2` | `mutate` | `pos(3)` | `ref(1), ignored(1)` | `sim:cas/cas::<module>` |
| `relgraph_set_marriage` | `2` | `mutate` | `pos(3)` | `ref(1), ignored(1)` | `sim:cas/cas::<module>` |
| `age_up_sim` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `caspart_has_tag` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `dump_active_modifiers` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `generate_merged_outfit` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `generate_offspring` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `get_buffs_from_part_ids` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `get_caspart_gender_compatible` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `get_caspart_hide_occult_flags` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `is_duplicate_merged_outfit` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `randomize_caspart` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `randomize_part_color` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `randomize_skintone_from_tags` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `remove_caspart` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `remove_caspart_by_bodytype` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `revert_modifiers_override` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:cas/cas::<module>` |
| `relgraph_set_steady` | `0` | `mutate` | `ref/wrapper` | `-` | *(none)* |

## 6. `_zone` (`24` Methods, `91` Call Sites)

| Method | Sites | Access | Inferred Signature | Return Shape | Example Caller |
|---|---:|---|---|---|---|
| `is_available_pack` | `20` | `read` | `pos(1)` | `value(12), bool(6)` | `core:sims4/common::<module>` |
| `get_world_description_id` | `15` | `read` | `pos(1/0)` | `var(11), value(2)` | `sim:zone::Zone.get_zone_info` |
| `is_granted_or_non_account_reward_item` | `10` | `read` | `pos(2)` | `bool(6), value(4)` | `sim:crafting/crafting_interactions::StartCraftingMixin.get_filtered_recipe_list.<listcomp>` |
| `get_lot_description_id` | `6` | `read` | `pos(2/0)` | `var(5), value(1)` | `sim:zone::Zone.get_zone_info` |
| `has_entitlement` | `6` | `read` | `pos(1)` | `bool(2), value(2)` | `sim:mtx::<module>` |
| `get_building_type` | `4` | `read` | `pos(1)` | `value(3), ref(1)` | `sim:objects/pools/ocean::Ocean._get_lot_locator_transforms` |
| `get_house_description_id` | `4` | `read` | `pos(3)` | `var(3), ref(1)` | `sim:civic_policies/street_civic_policy_service_handlers::generate_street_civic_policy_data` |
| `get_rent` | `4` | `read` | `pos(1)` | `var(2), value(1)` | `sim:business/business_service::BusinessService.on_multi_unit_zone_change` |
| `get_eco_footprint_value` | `3` | `read` | `pos(1)` | `var(2), ref(1)` | `sim:civic_policies/street_civic_policy_service_handlers::generate_street_civic_policy_data` |
| `get_world_id` | `3` | `read` | `pos(1)` | `var(2), returned(1)` | `sim:filters/tunable::LivesOnStreetFilterTerm._get_world_id_for_tuned_street` |
| `get_signed_lease_length` | `2` | `read` | `pos(1)` | `value(2)` | `sim:multi_unit/rental_unit_manager::RentalUnitManager.on_zone_load` |
| `get_world_and_lot_description_id_from_zone_id` | `2` | `read` | `pos(1)` | `tuple[2](2)` | `core:sims4/telemetry::_write_common_data` |
| `is_displayable` | `2` | `read` | `pos(1)` | `ref(1), bool(1)` | `sim:mtx::<module>` |
| `is_event_enabled` | `2` | `read` | `pos(1)` | `bool(1), ref(1)` | `sim:server/online_tests::IsLiveEventActive.__call__` |
| `set_initial_unit_rent_prices` | `2` | `mutate` | `pos(2/0)` | `ignored(1), value(1)` | `sim:business/business_service::BusinessService.on_multi_unit_zone_change` |
| `add_sim` | `1` | `mutate` | `pos(2)` | `ignored(1)` | `sim:sims/sim::Sim.on_add` |
| `get_hide_from_lot_picker` | `1` | `read` | `pos(2)` | `var(1)` | `sim:server_commands/developer_commands::get_hide_from_lot_picker` |
| `get_is_eco_footprint_compatible_for_world_description` | `1` | `read` | `pos(1)` | `value(1)` | `sim:eco_footprint/eco_footprint_state_provider_mixin::EcoFootprintStateProviderMixin.on_all_households_and_sim_infos_loaded` |
| `invite_sims_to_zone` | `1` | `mutate` | `ref/wrapper` | `ref(1)` | `sim:services/__init__::<module>` |
| `remove_sim` | `1` | `mutate` | `pos(2)` | `ignored(1)` | `sim:sims/sim::Sim.on_remove` |
| `show_mtx_lock_icon` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:mtx::<module>` |
| `create_venue` | `0` | `mutate` | `ref/wrapper` | `-` | *(none)* |
| `is_entitled_pack` | `0` | `read` | `ref/wrapper` | `-` | *(none)* |
| `is_installed_pack` | `0` | `read` | `ref/wrapper` | `-` | *(none)* |

## 7. `_placement` (`18` Methods, `46` Call Sites)

| Method | Sites | Access | Inferred Signature | Return Shape | Example Caller |
|---|---:|---|---|---|---|
| `get_placement_footprint_compound_polygon` | `8` | `read` | `pos(4/5/1)` | `var(4), returned(2)` | `sim:placement::<module>` |
| `ray_intersects_placement_3d` | `5` | `read` | `pos(0/6)` | `value(4), returned(1)` | `sim:placement::ray_intersects_placement_3d` |
| `remove_placement_footprint` | `4` | `mutate` | `pos(1/2)` | `ignored(4)` | `sim:placement::remove_placement_footprint` |
| `get_accurate_placement_footprint_polygon` | `3` | `read` | `pos(0)` | `value(2), ref(1)` | `sim:placement::<module>` |
| `get_object_height` | `3` | `read` | `pos(1)` | `ref(1), returned(1)` | `sim:placement::<module>` |
| `get_placement_footprint_bounds` | `3` | `read` | `pos(1)` | `ref(1), tuple[2](1)` | `sim:placement::<module>` |
| `get_placement_footprint_polygon` | `3` | `read` | `pos(0/1)` | `value(2), ref(1)` | `sim:placement::<module>` |
| `surface_supports_object_placement` | `3` | `read` | `pos(2)` | `ref(1), bool(1)` | `sim:placement::<module>` |
| `add_placement_footprint` | `2` | `mutate` | `pos(6/1)` | `ignored(2)` | `sim:placement::add_placement_footprint` |
| `generate_routing_goals_for_polygon` | `2` | `mutate` | `pos(25), kw[5+flush_planner,los_reference_pt,max_points,ignore_outer_penalty_amount,single_goal_only,los_routing_context,all_blocking_edges_block_los,provided_points,min_water_depth,max_water_depth,min_pond_water_depth,max_pond_water_depth,terrain_tags]` | `returned(1), var(1)` | `sim:placement::generate_routing_goals_for_polygon` |
| `get_sim_quadtree_for_zone` | `2` | `read` | `pos(1)` | `ref(1), value(1)` | `sim:placement::<module>` |
| `has_object_surface_footprint` | `2` | `read` | `pos(0)` | `ref(1), value(1)` | `sim:placement::<module>` |
| `validate_los_source_location` | `2` | `read` | `pos(1)` | `ref(1), bool(1)` | `sim:placement::<module>` |
| `validate_sim_location` | `2` | `read` | `pos(4)` | `ref(1), value(1)` | `sim:placement::<module>` |
| `get_object_surface_footprint_polygon` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:placement::<module>` |
| `get_routing_footprint_polygon` | `1` | `read` | `ref/wrapper` | `ref(1)` | `sim:placement::<module>` |
| `test_footprint_intersection` | `0` | `read` | `ref/wrapper` | `-` | *(none)* |
| `test_object_placement` | `0` | `read` | `ref/wrapper` | `-` | *(none)* |

## 8. Stubbing Priority for `OpenTS4-RS`
- **Pure read-only queries first (safe no-op/default stubs):** `_zone.is_available_pack`, `get_world_description_id`, `get_lot_description_id`, `get_house_description_id`, `_buildbuy.get_current_venue`, `get_block_id`, `is_location_pool`, `get_pond_id`, `is_location_outside`, `_pathing.get_default_agent_radius`, `test_connectivity_pt_pt`, `_placement.get_placement_footprint_compound_polygon`, `get_object_height`.
- **State-mutating calls (wire to real engine state next):** `_buildbuy` (`add_object_to_buildbuy_system`, `remove_object_from_buildbuy_system`, `add_object_to_household_inventory`, `remove_object_from_household_inventory`, `set_floor_feature`, `set_venue_owner_id`), `_pathing` (`add_footprint`, `remove_footprint`, `add_portal`, `add_fence`, `invalidate_navmesh`), `_placement` (`add_placement_footprint`, `remove_placement_footprint`), `_zone` (`add_sim`, `remove_sim`, `invite_sims_to_zone`).
