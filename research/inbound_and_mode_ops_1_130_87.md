# Inbound (`Client → Sim`) Entrypoints & Mode-Transition Capture (`opents4_probe`, Patch `1.130.87`)

Read-only map of Python `Client → Sim` entrypoints extracted from `Gameplay/*.zip` and documentation for the new [`probe_inbound_ops.py`](file:///Users/kyle/OpenTS4-RS/ts4_probe/opents4_probe/probe_inbound_ops.py) hook module.

**Built script archive:** [opents4_probe.ts4script](file:///Users/kyle/OpenTS4-RS/ts4_probe/dist/opents4_probe.ts4script) (`25,401` B, `10` Python 3.7.9 `.pyc` files, magic `420d0d0a`)

> **Deploy note:** `ts4_probe/dist/opents4_probe.ts4script` is rebuilt and ready to drop into `Documents/Electronic Arts/The Sims 4/Mods/`. (Because `pgrep` inside the sandbox cannot inspect macOS process lists, drop it into `Mods/` only after closing the game.)

---

## 1. Static Inbound Entrypoint Map (`Gameplay/*.zip`)

| Module (`Archive`) | Function / Method | Role | Hooked in `probe_inbound_ops.py`? |
|---|---|---|---|
| `areaops.pyc` (`simulation.zip`) | `_areaops.op_request` | Native client→sim area/mode request funnel *(also `save_gsi`, `load_gsi`, `trigger_assert`)* | **Yes** |
| `sims4/commands.pyc` (`core.zip`) | `execute(command_line, _connection)` | Primary client→sim command & UI action dispatch (also detects `cas.*` / `enter_cas` / `modify_in_cas`) | **Yes** |
| `sims4/commands.pyc` (`core.zip`) | `client_cheat(s, context)` | Client cheat command path | **Yes** |
| `build_buy.pyc` (`simulation.zip`) | `c_api_buildbuy_session_begin(zone_id, account_id)` | Enter Build/Buy mode → sets mode tag to **`buildbuy`** | **Yes** |
| `build_buy.pyc` (`simulation.zip`) | `c_api_buildbuy_session_end(zone_id, account_id, zone_data_change)` | Exit Build/Buy mode → flushes JSON + resets mode tag to **`live`** | **Yes** |
| `build_buy.pyc` (`simulation.zip`) | `c_api_set_object_location` / `c_api_set_object_location_ex` | Place / move object in Build/Buy | **Yes** |
| `build_buy.pyc` (`simulation.zip`) | `c_api_house_inv_obj_added` / `c_api_house_inv_obj_removed` | Household inventory add / remove | **Yes** |
| `build_buy.pyc` (`simulation.zip`) | `c_api_modify_household_funds` | Build/Buy purchase / refund delta | **Yes** |
| `build_buy.pyc` (`simulation.zip`) | `c_api_wall_contour_update` / `c_api_navmesh_update` | Structural / navmesh invalidation | **Yes** |
| `build_buy.pyc` (`simulation.zip`) | `c_api_buildbuy_venue_type_changed` / `c_api_buildbuy_lot_traits_changed` | Lot metadata edits | **Yes** |
| `server/client.pyc` (`simulation.zip`) | `select_interaction`, `set_active_sim_by_id` | Pie-menu choice & Sim switching | **Yes** |
| `server/client.pyc` (`simulation.zip`) | `start_live_drag`, `end_live_drag`, `cancel_live_drag`, `sell_live_drag_object` | Live-mode object drag & sell | **Yes** |
| `ui/ui_dialog_service.pyc` (`simulation.zip`) | `dialog_respond`, `dialog_cancel`, `dialog_pick_result`, `dialog_text_input` | Client responses to UI dialogs | **Yes** |
| `server/client.pyc` (`simulation.zip`) | `send_message(self, msg_id, msg)` | Outbound `Sim → Client` (wrapped separately so `op_stats.json` stays untouched) | **Yes** (`op_stats_modes.json`) |

*(Note: `cas/cas.pyc` only exposes `OutfitOverrideOptionFlags` and native `_cas`, so CAS mode entry is detected best-effort from `sims4.commands.execute` command prefixes `cas.`, `enter_cas`, and `modify_in_cas`.)*

---

## 2. Output Files & JSON Schemas

Both files are written under `Documents/Electronic Arts/The Sims 4/OpenTS4_Probe/` on:
- **Build/Buy exit** (`c_api_buildbuy_session_end`)
- **Zone teardown** (`Zone.on_teardown`)
- **Manual console command:** `opents4.flush_inbound`

*(Existing `op_stats.json` from `probe_op_stats.py` is **not** overwritten.)*

### `inbound_ops.json`
```json
{
  "reason": "buildbuy_exit | zone_teardown | manual",
  "current_mode": "live | buildbuy | cas",
  "mode_transitions": [
    { "from": "live", "to": "buildbuy", "trigger": "c_api_buildbuy_session_begin" }
  ],
  "unique_entries": 42,
  "inbound": [
    { "source": "sims4.commands.execute", "name": "ui.dialog.respond", "mode": "live", "count": 1, "bytes": 17 }
  ]
}
```

### `op_stats_modes.json`
```json
{
  "reason": "buildbuy_exit | zone_teardown | manual",
  "current_mode": "live | buildbuy | cas",
  "mode_transitions": [...],
  "unique_mode_msgs": 12,
  "unique_mode_ops": 140,
  "messages": [
    { "mode": "buildbuy", "msg_id": 11, "msg_name": "MSG_OBJECTS_VIEW_UPDATE", "count": 32, "bytes": 14820 }
  ],
  "operations": [
    { "mode": "buildbuy", "op_type": 41, "op_name": "OBJECT_CREATE", "manager_id": 1, "count": 2, "bytes": 740 }
  ]
}
```

---

## 3. 3-Step Live Test Checklist

1. **Drop & Load Lot:** Replace `Mods/opents4_probe.ts4script` with [opents4_probe.ts4script](file:///Users/kyle/OpenTS4-RS/ts4_probe/dist/opents4_probe.ts4script) (while game is closed), launch, and load into a live lot.
2. **Build/Buy Toggle:** Enter Build/Buy, **place 1 cheap item**, **delete it** (or move it once), then exit Build/Buy (triggers an automatic flush to `inbound_ops.json` and `op_stats_modes.json`).
3. **CAS & Exit:** *(Optional)* Open CAS / edit a Sim and return, then run `opents4.flush_inbound` or exit the lot / quit the game so `zone_teardown` flushes the final snapshot.

---

## 4. Live Capture Results (macOS `1.130.87.1220`, Zone `0x45c17b36dd10cba`)

Archived read-only under [ts4probe_output/macos/](file:///Users/kyle/OpenTS4-RS/ts4probe_output/macos/) (`inbound_ops.json`, `op_stats_modes.json`, `op_stats.json`, `probe.log`). **Zero errors or skipped hooks** in `probe.log`.

**Captured mode transitions:**
1. `live → buildbuy` (`c_api_buildbuy_session_begin`)
2. `buildbuy → live` (`c_api_buildbuy_session_end`)
3. `live → cas` (`sims.modify_in_cas_with_householdId`)

### 4.1 `inbound_ops.json` Summary (`253` Calls, `13` Unique Entries, `202` B)

| Mode | Unique Entries | Total Calls | Bytes |
|---|---:|---:|---:|
| **`live`** | `5` | `125` | `95` |
| **`cas`** | `4` | `124` | `107` |
| **`buildbuy`** | `4` | `4` | `0` |

| Mode | Source | Name | Count | Bytes |
|---|---|---|---:|---:|
| `live` | `build_buy` | `c_api_set_object_location_ex` | `121` | `0` |
| `cas` | `build_buy` | `c_api_set_object_location_ex` | `121` | `0` |
| `cas` | `sims4.commands.client_cheat` | `sims.exit2caswithhouseholdid` | `1` | `66` |
| `live` | `sims4.commands.execute` | `sims.modify_in_cas_with_householdId` | `1` | `54` |
| `live` | `sims4.commands.execute` | `clock._set_milliseconds_per_sim_second` | `1` | `41` |
| `cas` | `sims4.commands.execute` | `clock._set_milliseconds_per_sim_second` | `1` | `41` |
| `live` | `Client` | `select_interaction` | `1` | `0` |
| `buildbuy` | `build_buy` | `c_api_buildbuy_session_begin` | `1` | `0` |
| `buildbuy` | `build_buy` | `c_api_buildbuy_session_end` | `1` | `0` |
| `buildbuy` | `build_buy` | `c_api_modify_household_funds` | `1` | `0` |
| `buildbuy` | `build_buy` | `c_api_set_object_location_ex` | `1` | `0` |
| `live` | `build_buy` | `c_api_wall_contour_update` | `1` | `0` |
| `cas` | `build_buy` | `c_api_wall_contour_update` | `1` | `0` |

*(Note: `areaops.op_request` and `UiDialogService.dialog_*` fired `0` times in this capture. The `121` `c_api_set_object_location_ex` calls in both `live` and `cas` are lot object placement reloads.)*

### 4.2 `op_stats_modes.json` Summary (`16` Mode-`MSG_*` Rows, `266` Mode-Op Rows)

| Mode | `MSG_*` IDs | Sends | `MSG_*` Bytes | `(op_type, mgr)` Pairs | Ops | Op Bytes |
|---|---:|---:|---:|---:|---:|---:|
| **`live`** | `8` | `1,333` | `2,756,925` | `121` | `6,307` | `2,626,734` |
| **`buildbuy`** | `1` (`11` only) | `316` | `9,123` | `18` | `384` | `1,013` |
| **`cas`** | `7` | `952` | `2,938,875` | `127` | `8,056` | `2,777,344` |

- **Outer `MessageTypes`:** `0` new IDs beyond the existing `9` (`5, 6, 11, 181, 223, 408, 1207, 5008, 5009`).
- **Build/Buy-only `(op_type, mgr)` pairs** *(not seen in `live` of this session)*:
  - `12` `SET_SCALE` (mgr `1`): `1` call, `5` B
  - `71` `SET_MONEY` (mgr `7`): `1` call, `16` B
  - `80` `OBJECT_RESET` (mgr `1`): `1` call, `10` B
  - `194` `SET_BUILDBUY_USE_FLAGS` (mgr `1`): `1` call, `2` B
  - `404` `SET_SCRATCHED_OVERLAY` (mgr `1`): `2` calls, `4` B *(previously seen on mgr `3`)*
- **CAS-only `(op_type, mgr)` pairs** *(not seen in `live` of this session)*:
  - `36` `SOUND_START` (mgr `0`): `1` call, `16` B *(previously seen on mgr `1`)*
  - `44` `SOCIAL_GROUP_DELETE` (mgr `2`): `3` calls, `0` B
  - `74` `HOUSEHOLD_DELETE` (mgr `7`): `161` calls, `0` B
  - `91` `SET_IS_NPC` (mgr `3`): `1` call, `2` B
  - `146` `ACCT_GOALS_STATUS_UPDATE` (mgr `3`): `1` call, `30` B *(previously seen on mgr `0`)*
  - `166` `UI_NOTIFICATION_SHOW` (mgr `3`): `1` call, `143` B
  - `409` `SET_HOUSEHOLD_NAME` (mgr `7`): `1` call, `9` B
  - `411` `SET_HOUSEHOLD_HOME_ZONE_ID` (mgr `7`): `1` call, `9` B
  - `416` `SET_HOUSEHOLD_SIMS` (mgr `7`): `343` calls, `3,028` B
  - `1259` `SET_ACCOUNT_DATA_FOR_CURRENT_USER` (mgr `0`): `10` calls, `295` B

### 4.3 Updated Outbound Coverage (`mac_cur ∪ win ∪ modes`)
- `ts4probe_output/macos/op_stats.json`: **`136`** unique `(op_type, manager_id)` pairs
- `ts4probe_output/windows/op_stats.json`: **`110`** unique `(op_type, manager_id)` pairs
- `ts4probe_output/macos/op_stats_modes.json`: **`136`** unique `(op_type, manager_id)` pairs
- **Exact programmatic union:** **`140 / 444`** unique `(op_type, manager_id)` pairs (**`133 / 444`** unique `Operation.Type` IDs ignoring `manager_id`) — up from the previous `136 / 444` lower bound.

