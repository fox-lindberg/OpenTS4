# Live Runtime Probe Verification (`opents4_probe`, Patch `1.130.87.1220`)

Summary of the live auto-run snapshot captured from macOS The Sims 4 (`Documents/Electronic Arts/The Sims 4/OpenTS4_Probe/`, zone `0x45c17b36dd10cba`, `probe.log` 0 errors).

## 1. Captured Files
- `boot_trace.json` (`7,239` B)
- `c_extensions.json` (`2,336,193` B)
- `engine.json` (`51,456` B)
- `live_lot.json` (`60,575` B)
- `protobufs.json` (`1,523,907` B)
- `runtime.json` (`668,716` B)
- `probe.log` (`912` B — clean auto-run on `Zone.on_loading_screen_animation_finished`)

## 2. Runtime Environment
- **Embedded Python:** `3.7.0 (default, Nov 9 2026, 16:42:02) [Clang 17.0.0 (clang-1700.0.13.5)]`
- **Platform:** `darwin` (`/Applications/EA Games/The Sims 4.app/Contents/MacOS/The Sims 4`)
- **Native modules discovered:** **`114 / 116` loaded** (`2` unavailable: `_cmsg`, `_routing` — confirming neither exists in `Simulation.dylib` or `Simulation_x64.dll`).

## 3. Static-vs-Live Native Module Confirmation
All **4** modules that had `0` static `IMPORT_NAME` sites in `Gameplay/*.zip` **are registered and live-importable** inside macOS `Simulation.dylib`:

| Module | Loaded Via | Attrs | Runtime Exports / Constants |
|---|---|---:|---|
| `_action_primitive` | `importlib` | `14` | `ACTION_LOADHOUSEHOLD`, `ACTION_LOADSIM`, `ACTION_LOADSIMS_BY_ZONE`, `ACTION_SAVESIM`, `ACTION_UPDATE_FAMILY_LAST_ACTIVE_SIM`, `ACTION_UPDATE_FAMILY_MONEY`, `DATA`, `DONE`, ... |
| `_mdz` | `importlib` | `4` | `get_zone_by_session_id` |
| `_primitive` | `importlib` | `9` | `STATUS_INITIAL`, `STATUS_STARTED`, `STATUS_STOPPED`, `STATUS_STOPPING`, `STATUS_STOP_REQUESTED` |
| `_social_module` | `importlib` | `4` | `post_wall` |

And all **7** remaining `Simulation_x64.dll` exports loaded straight out of `sys.modules`:
- `_tuning` (`BinaryTuning`, `BinaryTuningElement`, `BinaryTuningElementIterator`, `is_binary_merged_tuning`)
- `_sims4_collections` (`dictionary_intersection_values_match`, `frozendict`)
- `_collection_utils` (`dictionary_intersection_values_match`)
- `_guid` (`generate_s4guid`)
- `_profile` (`manitude_test_function`, `no_op_function`, `notify_gc_function`, `print_object_ref`)
- `_sim_irq` (`handle_sim_irq`)
- `_weakrefutils` (`clear_weak_refs`)

## 4. Live Lot Ground Truth Snapshot
- **Zone:** `0x45c17b36dd10cba`, **World:** `1902162923`, **Household:** `Fox` (`$9,585`)
- **Objects:** `111`
- **Sims:** `1` (`Alden Fox`, `id=314152133410816058`, `13` CASP outfit part IDs, `24` active buffs, `8` motives)
