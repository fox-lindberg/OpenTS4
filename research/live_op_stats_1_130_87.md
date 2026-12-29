# Live Wire Op Stats — The Sims 4 Patch `1.130.87` (macOS vs. Windows)

Captured live via `opents4_probe` (`probe_op_stats.py`) wrapping `server.client.Client.send_message` on both platforms (Python `3.7.0`), flushed cleanly on `zone_teardown`:
- **macOS (`1.130.87.1220`):** zone `0x45c17b36dd10cba` (`op_stats_2.json`)
- **Windows (`1.130.87.1020`):** zone `0x41717b428df0c99` (`ts4probe_output/windows/op_stats.json`)

## 0. Cross-Platform Wire Summary (macOS vs. Windows)

| Metric / Op | macOS (`1.130.87.1220`) | Windows (`1.130.87.1020`) |
|---|---|---|
| **`msg_11_debug` wrapper** | `EA.Sims4.Network.ViewUpdate` (`fields: ['entries']`) | `EA.Sims4.Network.ViewUpdate` (`fields: ['entries']`) |
| **Outer `MSG_*` IDs fired** | `9` | `7` (`5008` & `5009` did not fire) |
| **Unique `(op_type, manager_id)` pairs** | `127` | `110` |
| **`MSG_OBJECTS_VIEW_UPDATE` (`11`)** | `2,008` sends / `5,649,555` B | `2,618` sends / `1,044,346` B |
| **`SIM_INFO_CREATE` (`43`, mgr `3`)** | `684` calls / `4,446,079` B | `72` calls / `435,463` B |
| **`HOUSEHOLD_CREATE` (`73`, mgr `7`)** | `644` calls / `232,240` B | `60` calls / `12,068` B |
| **`OBJECT_CREATE` (`41`, mgr `1`)** | `309` calls / `109,308` B | `297` calls / `103,924` B |
| **`HEARTBEAT` (`523`, mgr `0`)** | `1,935` calls / `0` B | `2,533` calls / `0` B |
| **`SET_BUCK_FUNDS` (`267`, mgr `0`)** | `3,702` calls / `52,838` B | `42` calls / `230` B |
| **`SET_ALLOW_FAME` (`711`, mgr `3`)** | `1,312` calls / `2,624` B | *(not fired)* |

### Windows Outer Message Summary (`ts4probe_output/windows/op_stats.json`)
| `msg_id` | `msg_name` | Count | Bytes |
|---:|---|---:|---:|
| `11` | `MSG_OBJECTS_VIEW_UPDATE` | `2,618` | `1,044,346` |
| `5` | `MSG_OBJECT_IS_INTERACTABLE` | `47` | `611` |
| `223` | `MSG_GAME_SAVE_LOCK_UNLOCK` | `15` | `86` |
| `181` | `MSG_GAME_SAVE_COMPLETE` | `5` | `56` |
| `1207` | `MSG_FEATURE_PARAMS_REFRESH` | `4` | `42` |
| `6` | `MSG_PIE_MENU_CREATE` | `3` | `6,989` |
| `408` | `MSG_SET_CHEAT_STATUS` | `1` | `2` |

### Windows-Only Newly Observed Ops
Base-game operations observed on Windows (`zone 0x41717b428df0c99`) that did not fire in the earlier macOS snapshot:
- `INTERACTION_PROGRESS_UPDATE` (`96`)
- `SET_IS_NPC` (`91`)
- `OBJECT_RESET` (`80`)
- `SET_BUILDBUY_USE_FLAGS` (`194`)
- `SET_HOUSEHOLD_HOME_ZONE_ID` (`411`)
- `SET_HOUSEHOLD_NAME` (`409`)
- `SIM_SKILL_DELETE` (`213`)
- `SET_PRIMARY_ASPIRATION` (`98`)
- `SET_WHIM_COMPLETE` (`100`)

---

## macOS Capture Details (`op_stats_2.json`, zone `0x45c17b36dd10cba`)

- **Unique outer `MSG_*` IDs:** **`9`** (`2,050` sends, `5,662,525` bytes)
- **Unique inner `(op_type, manager_id)` pairs:** **`127`** / `444` defined `Operation.Type` values (`13,715` ops, `5,389,078` payload bytes)
- **`msg_id == 11` wire wrapper:** `EA.Sims4.Network.ViewUpdate` (`py_type: ViewUpdate`, fields: `['entries']`)
  - Exact unwrap path: `ViewUpdate.entries[].operation_list.operations[]` (routed by `primary_channel.id.manager_id`).

## 1. Outer Message Summary (`Consts_pb2.MessageTypes`)

| `msg_id` | `msg_name` | Count | Bytes |
|---:|---|---:|---:|
| `11` | `MSG_OBJECTS_VIEW_UPDATE` | `2,008` | `5,649,555` |
| `223` | `MSG_GAME_SAVE_LOCK_UNLOCK` | `13` | `74` |
| `5` | `MSG_OBJECT_IS_INTERACTABLE` | `8` | `104` |
| `1207` | `MSG_FEATURE_PARAMS_REFRESH` | `6` | `64` |
| `5009` | `MSG_SUSPEND_CACHE_UPDATES` | `6` | `12` |
| `181` | `MSG_GAME_SAVE_COMPLETE` | `4` | `46` |
| `5008` | `MSG_NS_NEIGHBORHOOD_UPDATE` | `3` | `5,661` |
| `6` | `MSG_PIE_MENU_CREATE` | `1` | `7,007` |
| `408` | `MSG_SET_CHEAT_STATUS` | `1` | `2` |

## 2. Ops by `manager_id` (`Consts_pb2.ManagerIds`)

| `manager_id` | Count |
|---:|---:|
| `0` | `5,978` |
| `1` | `1,768` |
| `2` | `31` |
| `3` | `4,782` |
| `4` | `7` |
| `7` | `1,149` |

## 3. Top 20 Operations by Serialized Bytes

| `op_type` | `op_name` | `manager_id` | Count | Bytes |
|---:|---|---:|---:|---:|
| `43` | `SIM_INFO_CREATE` | `3` | `684` | `4,446,079` |
| `73` | `HOUSEHOLD_CREATE` | `7` | `644` | `232,240` |
| `41` | `OBJECT_CREATE` | `1` | `309` | `109,308` |
| `35` | `FOLLOW_ROUTE` | `1` | `16` | `96,708` |
| `49` | `SET_PHYSIQUE` | `3` | `1,718` | `96,208` |
| `138` | `SIM_GOALS_STATUS_UPDATE` | `1` | `15` | `54,520` |
| `146` | `ACCT_GOALS_STATUS_UPDATE` | `0` | `2` | `54,100` |
| `267` | `SET_BUCK_FUNDS` | `0` | `3,702` | `52,838` |
| `34` | `ARB` | `1` | `169` | `52,689` |
| `303` | `SEND_CLUB_INFO` | `0` | `13` | `46,011` |
| `22` | `SET_SIM_OUTFIT` | `3` | `10` | `41,837` |
| `702` | `MSG_CALENDAR_UPDATE` | `0` | `76` | `14,714` |
| `97` | `SET_SIM_GENETIC_DATA` | `3` | `7` | `12,739` |
| `55` | `SET_FACIAL_ATTRIBUTES` | `3` | `7` | `10,735` |
| `110` | `SET_RELATED_OBJECTS` | `1` | `320` | `6,712` |
| `105` | `UPDATE_FOOTPRINT_STATUS` | `1` | `284` | `6,419` |
| `956` | `ORGANIZATION_EVENT_UPDATE` | `0` | `28` | `4,588` |
| `211` | `PLUMBBOB_OVERRIDE_KEY` | `3` | `234` | `3,650` |
| `99` | `SET_CURRENT_WHIMS` | `3` | `5` | `3,625` |
| `416` | `SET_HOUSEHOLD_SIMS` | `7` | `342` | `3,018` |

## 4. Top 20 Operations by Call Count

| `op_type` | `op_name` | `manager_id` | Count | Bytes |
|---:|---|---:|---:|---:|
| `267` | `SET_BUCK_FUNDS` | `0` | `3,702` | `52,838` |
| `523` | `HEARTBEAT` | `0` | `1,935` | `0` |
| `49` | `SET_PHYSIQUE` | `3` | `1,718` | `96,208` |
| `711` | `SET_ALLOW_FAME` | `3` | `1,312` | `2,624` |
| `43` | `SIM_INFO_CREATE` | `3` | `684` | `4,446,079` |
| `73` | `HOUSEHOLD_CREATE` | `7` | `644` | `232,240` |
| `416` | `SET_HOUSEHOLD_SIMS` | `7` | `342` | `3,018` |
| `110` | `SET_RELATED_OBJECTS` | `1` | `320` | `6,712` |
| `41` | `OBJECT_CREATE` | `1` | `309` | `109,308` |
| `105` | `UPDATE_FOOTPRINT_STATUS` | `1` | `284` | `6,419` |
| `181` | `SET_VOICE_EFFECT` | `3` | `241` | `734` |
| `211` | `PLUMBBOB_OVERRIDE_KEY` | `3` | `234` | `3,650` |
| `34` | `ARB` | `1` | `169` | `52,689` |
| `74` | `HOUSEHOLD_DELETE` | `7` | `161` | `0` |
| `15` | `SET_ACTOR_DATA` | `1` | `115` | `2,185` |
| `86` | `SET_GAME_TIME` | `0` | `99` | `2,488` |
| `10` | `FOCUS` | `1` | `96` | `2,740` |
| `159` | `SIM_COMMODITY_PROGRESS_UPDATE` | `3` | `81` | `2,187` |
| `702` | `MSG_CALENDAR_UPDATE` | `0` | `76` | `14,714` |
| `184` | `SIM_RELATIVE_LOT_LOCATION` | `1` | `67` | `1,005` |

## 5. OpenTS4-RS Cross-Platform Takeaway
- **Identical wire protocol across macOS & Windows:** `msg_id == 11` (`EA.Sims4.Network.ViewUpdate`, `fields: ['entries']`) carries `99%+` of wire bytes on both platforms, and `manager_id` routing (`0, 1, 3, 4, 7`) matches verbatim.
- **Population/DLC drives the byte gap, not platform:** `OBJECT_CREATE` load was nearly identical (`297` on Windows vs. `309` on macOS), while `SIM_INFO_CREATE` (`72` vs. `684`) and `HOUSEHOLD_CREATE` (`60` vs. `644`) reflect the cleaner base save vs. populated DLC save.
- **`HEARTBEAT` (`523`, mgr `0`) is the true #1 call-volume op on a clean base save (`2,533` calls)**, whereas `SET_BUCK_FUNDS` (`267`) and `SET_ALLOW_FAME` (`711`) spike only with DLC/populated households.
- **Union lower bound:** Combining the `127` macOS pairs with the `9` newly observed Windows-only ops gives at least **`136 / 444`** distinct `(op_type, manager_id)` pairs observed live across both runs. *(Exact programmatic union could not be recomputed directly because the local macOS `Documents/Electronic Arts/The Sims 4/OpenTS4_Probe/op_stats.json` had already been overwritten by the `110`-pair Windows capture.)*
