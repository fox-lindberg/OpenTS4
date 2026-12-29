# `ARB` (`op_type: 34`) Raw `arb_data` Pipeline & Capture Spec (Patch `1.130.87`)

Read-only mapping of how `ARB` (`op_type: 34`, `EA.Sims4.Network.AnimationRequestBlock`) is constructed in Python, serialized inside `Simulation.dylib`'s embedded `Sims3::Animation` engine, and transmitted over `_omega.send`.

**Companion docs:** [animation_arb_jazz_clip_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/animation_arb_jazz_clip_1_130_87.md) · [ghidra_simulation_deep_1_130_87.md](file:///Users/kyle/OpenTS4-RS/research/ghidra_simulation_deep_1_130_87.md)

---

## 1. Wire Protobuf Framing (`Animation_pb2.AnimationRequestBlock`)

Sent inside `ViewUpdate.entries[].operation_list.operations[]` with **`op_type = 34` (`ARB`)**, **`manager_id = 1`**:

| Field # | Name | Label / Type | Role |
|---:|---|---|---|
| **`1`** | **`arb_data`** | `required bytes` | **Opaque serialized `Sims3::Animation::AnimationRequestBlock` stream** |
| `2` | `event_handlers` | `repeated msg:AnimationEventHandler` | `{ event_type: u32, event_id: u32, tag: u64 }` callbacks back to Python |
| `3` | `objects_to_reset` | `repeated msg:ManagerObjectId` | Reset actor IDs on abort/cancel |
| `4` | `is_interruptible` | `optional bool` | Interrupt flag |
| `5` | `should_analyze` | `optional bool` | Timing/boundary analysis flag |

*(Live macOS volume from [op_stats_modes.json](file:///Users/kyle/OpenTS4-RS/ts4probe_output/macos/op_stats_modes.json): **`209` calls / `66,739` B**, avg **`319` B/op** — `112` in `live`, `97` in `cas`, `0` in `buildbuy`.)*

---

## 2. Python → Native `Sims3::Animation` Construction Path

### `core.zip:native/animation/arb.pyc`
- **`ArbBase`:** `schedule`, `_actors`, `_events`, `_get_boundary_conditions`, `_begin_synchronized_group`, `_end_synchronized_group`, `get_estimated_duration`, `_get_timing`, `is_valid`, `_add_custom_event`, `_ends_in_looping_content`.
- **`NativeArb(ArbBase)`:** `get_boundary_conditions`, `add_custom_event`, `ends_in_looping_content`, `synchronized`, `register_event_handler`, `handle_events`, `get_timing`, `append`.
- **Supporting types:** `ClipEventType`, `ArbEventData`, `_ArbEventHandler`, `_ArbSyncGroup`, `BoundaryCondition`, `BoundaryConditionInfo`, `BlockOnAnimationTag`.

### `simulation.zip:animation/arb.pyc`
- **`Arb(NativeArb)`:** `actor_ids`, `request_info`, `append`, `add_request_info`, `log_request_history`.

### `Simulation.dylib` Native Binding (`arm64`)
- `EA::Sims4::S3AnimationModule::InstanceManager<Sims3::Animation::AnimationRequestBlock, ..., ArbPythonBindings>`
- `Sims3::Animation::Delegator<Sims3::Animation::AnimationRequestBlockDelegate>`
- Key native methods:
  - `_request(state_name, arb)` — requests a `JAZZ` (`0x02D5DF13`) state transition into the native `ARB`
  - `_append(arb, safe_mode=True, force_sync)` — appends/merges a child `ARB` timeline
- Guard string: `"Python Arb instance is not bound to a native AnimationRequestBlock"`.

---

## 3. Exact Next Step to Capture Raw `arb_data` Bytes Live
Because `op_stats*.json` aggregates counts/bytes only, the inner byte layout of `arb_data` (`Sims3::Animation::AnimationRequestBlock` wire serialization) is not yet sampled verbatim. Whenever we want to inspect it:
- Inside `probe_op_stats.py` (`_tally_operation`), add a one-shot read-only capture for `op_type == 34`:
  ```python
  if op_type == 34 and len(_ARB_SAMPLES) < 5:
      _ARB_SAMPLES.append(bytes(op_data).hex())
  ```
- Parse each captured hex blob with `Animation_pb2.AnimationRequestBlock.FromString(...)` to inspect `arb_data` alongside `event_handlers` and `is_interruptible`.
