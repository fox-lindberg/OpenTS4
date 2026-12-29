# The Sims 4 Client↔Simulation Wire Boundary & Protobuf Inventory (Patch `1.130.87`)

Read-only map of the **`_omega`**, **`_areaops`**, and **`generated.zip` protobuf** boundary between the native client (`The Sims 4` / `TS4_x64.exe`) and the Python simulation.

**Tool:** [inspect_wire_boundary.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_wire_boundary.py) (strictly read-only, pure Python in-memory protobuf descriptor stub — zero external dependencies)

**Targets inspected:**
- `~/OpenTS4-RS/iwin/The Sims 4/Game/Bin/Python/generated.zip` (**57 / 57** `*_pb2.pyc` modules loaded, **0 errors**; `co_code` and `co_names` identical to macOS `Contents/Python/generated.zip`)
- `~/OpenTS4-RS/iwin/The Sims 4/Data/Simulation/Gameplay/` (`base.zip`, `core.zip`, `simulation.zip` — byte-identical to macOS)

---

## 1. High-Level Wire Architecture

All simulation→client traffic funnels through a single, remarkably narrow choke point:

```mermaid
flowchart LR
    A["distributor/system.py<br/>(process_events, _send_view_updates_for_client,<br/>send_op_with_no_owner_immediate)"] --> B["server.client.Client.send_message"]
    C["account.py / cheat_service.py /<br/>developer_commands.py / localization_commands.py"] --> B
    B --> D["omega.send"]
    D --> E["_omega.send (C++ in Simulation.dylib / _x64.dll)"]
    F["areaops.py<br/>(op_request, save_gsi, load_gsi, trigger_assert)"] --> G["_areaops (C++)"]
```

- **`_omega` call sites:** `_omega.send` is called **only** inside `simulation.zip:omega.py`, and `omega.send` is called directly **only** inside `simulation.zip:server.client.Client.send_message`.
- **`_areaops` call sites:** `_areaops.op_request`, `save_gsi`, `load_gsi`, and `trigger_assert` are wrapped **only** inside `simulation.zip:areaops.py`.
- **Top-level `send_message` callers in `simulation.zip` (7 scopes):**
  - `distributor/system.py`: `send_op_with_no_owner_immediate`, `process_events`, `_send_view_updates_for_client`
  - `server/account.py`: `send_options_to_client`
  - `server_commands/developer_commands.py`: `_on_started`
  - `server_commands/localization_commands.pyc`: `localization_validate_strings`
  - `services/cheat_service.py`: `send_to_client`

---

## 2. Core Envelope & Dispatch Enums

### `DistributorOps_pb2.Operation` (Primary Replication Envelope)
| Field # | Label | Type | Name |
|---:|---|---|---|
| 1 | `required` | `enum Operation.Type` | `type` |
| 2 | `optional` | `bytes` | `data` |
| 3 | `optional` | `enum MessageTypes` | `data_context` |
| 4 | `optional` | `fixed32` | `primary_channel_mask_override` |
| 5 | `repeated` | `message OperationChannel` | `additional_channels` |

- **`DistributorOps_pb2.Operation.Type`:** **`444` operation types** (`OBJECT_DELETE = 1`, `SET_TRANSFORM = 2`, `SET_LOCATION = 3`, `SET_MODEL = 4`, `SET_RIG = 5`, `ROUTE_CANCEL = 7`, `SET_FOOTPRINT = 8`, `ROUTE_UPDATE = 9`, `FOCUS = 10`, `UI_UPDATE = 16`, `SET_INTERACTABLE = 17`, `SOUND_STOP = 18`, `VFX_STOP = 20`, `SET_SIM_ACTIVE = 21`, `SET_SIM_OUTFIT = 22`, `SET_TINT = 23`, `SET_OPACITY = 24`, `SET_GEOMETRY_STATE = 25`, `SET_VISIBILITY = 26`, `SET_MATERIAL_STATE = 27`, ...)
- **`Consts_pb2.MessageTypes`:** **`320` message IDs** (`MSG_INVALID = 0`, `MSG_OBJECT_UPDATE = 2`, `MSG_SIM_UPDATE = 3`, `MSG_OBJECT_IS_INTERACTABLE = 5`, `MSG_PIE_MENU_CREATE = 6`, `MSG_SELECTABLE_SIMS_UPDATE = 7`, `MSG_COMMAND_UPDATE = 8`, `MSG_SIM_SIMOLEANS_UPDATE = 9`, `MSG_SIM_RELATIONSHIP_UPDATE = 10`, `MSG_OBJECTS_VIEW_UPDATE = 11`, `MSG_TRAVEL_MENU_CREATE = 14`, `MSG_CAMERA_FOCUS_EVENT = 16`, `MSG_SIM_INTERACTION_QUEUE_VIEW_ADD = 22`, ...)
- **`Consts_pb2.ManagerIds`:** **`11` values** (`MGR_UNMANAGED = 0`, `MGR_OBJECT = 1`, `MGR_SOCIAL_GROUP = 2`, `MGR_SIM_INFO = 3`, `MGR_CLIENT = 4`, `MGR_SITUATION = 5`, `MGR_PARTY = 6`, `MGR_HOUSEHOLD = 7`, `MGR_SYSTEM = 8`, `MGR_INVENTORY = 9`, `MGR_TRAVEL_GROUP = 10`).
- **`Consts_pb2.OpCodeTypes`:** `OPC_INVALID = 0`, `OPC_DELETE_COMPLETE = 1`.

---

## 3. Message Direction & Flow Categories

| Direction / Role | Primary `*_pb2` Modules |
|---|---|
| **Simulation → Client replication (`Operation` stream)** | `Distributor_pb2`, `DistributorOps_pb2` (`248` msgs), `Animation_pb2`, `Audio_pb2`, `VFX_pb2`, `Routing_pb2`, `Vehicles_pb2`, `Outfits_pb2`, `DebugVisualization_pb2` |
| **UI / Dialogs / Menus / Localization** | `UI_pb2` (`122` msgs), `Dialog_pb2` (`60` msgs), `Localization_pb2`, `InteractionOps_pb2`, `Calendar_pb2`, `CustomSchedule_pb2`, `Clubs_pb2`, `Rewards_pb2` |
| **Client → Simulation commands & area/zone lifecycle** | `Commands_pb2`, `Area_pb2`, `Lot_pb2`, `BuildBuy_pb2`, `MoveInMoveOut_pb2`, `Venue_pb2`, `Business_pb2`, `Restaurant_pb2`, `Roommates_pb2` |
| **Persistence, Saves, Tray & Exchange** | `GameplaySaveData_pb2` (`221` msgs), `SimObjectAttributes_pb2` (`162` msgs), `FileSerialization_pb2` (`60` msgs), `Exchange_pb2` (`53` msgs), `SituationPersistence_pb2`, `ChunkHeaders_pb2`, `ChunkPersistence_pb2`, `LotTemplate_pb2`, `PersistenceBlobs_pb2`, `PersistenceControl_pb2`, `Sparse_pb2` |
| **Core Types, Telemetry & Platform Services** | `Consts_pb2`, `S4Common_pb2`, `Math_pb2`, `ResourceKey_pb2`, `Telemetry_pb2`, `Social_pb2`, `Events_pb2`, `Kingdom_pb2`, `LiveEvent_pb2`, `WeatherSeasons_pb2`, `Memories_pb2`, `Commodities_pb2`, `Sims_pb2`, `Situations_pb2`, `Loot_pb2` |
| **Store / MTX / Legacy / Empty** | `MTXCatalog_pb2`, `MTXEntitlement_pb2`, `UMMessage_pb2`, `RestApi_pb2`, `SimsCustomOptions_pb2` (`0` msgs / `0` enums) |

---

## 4. Complete `generated.zip` Protobuf Inventory (`57 / 57` Modules)

- **Total top-level messages:** **`1,432`** (`6,361` fields)
- **Total top-level enums:** **`200`** (`2,277` values)

| Module | Msgs | Fields | Enums | Enum Vals | Key Enums |
|---|---:|---:|---:|---:|---|
| `protocolbuffers.Animation_pb2` | 10 | 55 | 4 | 29 | `AwarenessChannelName`, `EventType`, `ChannelEvaluationMode`, ... |
| `protocolbuffers.Area_pb2` | 8 | 36 | 1 | 10 | `SocialNotificationType` |
| `protocolbuffers.Audio_pb2` | 4 | 13 | 0 | 0 | — |
| `protocolbuffers.BuildBuy_pb2` | 12 | 63 | 0 | 0 | — |
| `protocolbuffers.Business_pb2` | 55 | 256 | 2 | 10 | `EntryType`, `BusinessRuleState` |
| `protocolbuffers.Calendar_pb2` | 2 | 3 | 0 | 0 | — |
| `protocolbuffers.ChunkHeaders_pb2` | 4 | 9 | 0 | 0 | — |
| `protocolbuffers.ChunkPersistence_pb2` | 2 | 3 | 0 | 0 | — |
| `protocolbuffers.Clubs_pb2` | 6 | 19 | 2 | 17 | `ClubCriteriaCategory`, `ClubInteractionRuleStatus` |
| `protocolbuffers.Commands_pb2` | 5 | 7 | 0 | 0 | — |
| `protocolbuffers.Commodities_pb2` | 23 | 115 | 6 | 19 | `SentimentSignType`, `SentimentDurationType`, `RelationshipTrackType`, ... |
| `protocolbuffers.Consts_pb2` | 3 | 7 | 44 | 954 | `ManagerIds`, `MessageTypes`, `OnlinePresenceStatus`, ... |
| `protocolbuffers.CustomSchedule_pb2` | 16 | 58 | 1 | 4 | `ScheduleOutfitSetting` |
| `protocolbuffers.DebugVisualization_pb2` | 4 | 17 | 2 | 6 | `Alignment`, `VertAlign` |
| `protocolbuffers.Dialog_pb2` | 60 | 430 | 17 | 151 | `UiDialogChoiceUiRequest`, `Action`, `Type`, ... |
| `protocolbuffers.DistributorOps_pb2` | 248 | 660 | 18 | 510 | `Type`, `UpdateType`, `ClubMessageType`, ... |
| `protocolbuffers.Distributor_pb2` | 2 | 3 | 0 | 0 | — |
| `protocolbuffers.Events_pb2` | 17 | 83 | 1 | 12 | `EventVersion` |
| `protocolbuffers.Exchange_pb2` | 53 | 317 | 2 | 6 | `TrayMetadataVersion`, `BaseUriType` |
| `protocolbuffers.FileSerialization_pb2` | 60 | 430 | 7 | 62 | `PersistenceActions`, `ActionOperationType`, `ActionErrorType`, ... |
| `protocolbuffers.GameplaySaveData_pb2` | 221 | 993 | 15 | 57 | `EcoFootprintStateType`, `SimLifeSpan`, `ClubOutfitSetting`, ... |
| `protocolbuffers.InteractionOps_pb2` | 16 | 66 | 1 | 2 | `InteractableFlags` |
| `protocolbuffers.Kingdom_pb2` | 14 | 47 | 0 | 0 | — |
| `protocolbuffers.LiveEvent_pb2` | 1 | 2 | 1 | 3 | `LiveEventType` |
| `protocolbuffers.Localization_pb2` | 4 | 49 | 2 | 13 | `TokenType`, `GenderFlags` |
| `protocolbuffers.Loot_pb2` | 1 | 5 | 0 | 0 | — |
| `protocolbuffers.LotTemplate_pb2` | 3 | 27 | 0 | 0 | — |
| `protocolbuffers.Lot_pb2` | 2 | 22 | 0 | 0 | — |
| `protocolbuffers.MTXCatalog_pb2` | 7 | 41 | 5 | 16 | `BundleContainment`, `ProductType`, `ViewedState`, ... |
| `protocolbuffers.MTXEntitlement_pb2` | 1 | 1 | 0 | 0 | — |
| `protocolbuffers.Math_pb2` | 5 | 12 | 0 | 0 | — |
| `protocolbuffers.Memories_pb2` | 2 | 5 | 0 | 0 | — |
| `protocolbuffers.MoveInMoveOut_pb2` | 3 | 20 | 0 | 0 | — |
| `protocolbuffers.Outfits_pb2` | 13 | 42 | 0 | 0 | — |
| `protocolbuffers.PersistenceBlobs_pb2` | 1 | 5 | 0 | 0 | — |
| `protocolbuffers.PersistenceControl_pb2` | 7 | 36 | 0 | 0 | — |
| `protocolbuffers.ResourceKey_pb2` | 2 | 4 | 0 | 0 | — |
| `protocolbuffers.RestApi_pb2` | 1 | 7 | 0 | 0 | — |
| `protocolbuffers.Restaurant_pb2` | 8 | 24 | 2 | 8 | `ItemType`, `RestaurantOutfitType` |
| `protocolbuffers.Rewards_pb2` | 1 | 1 | 0 | 0 | — |
| `protocolbuffers.Roommates_pb2` | 6 | 21 | 0 | 0 | — |
| `protocolbuffers.Routing_pb2` | 26 | 94 | 5 | 16 | `DataType`, `LadderType`, `PortalAlignment`, ... |
| `protocolbuffers.S4Common_pb2` | 17 | 58 | 6 | 31 | `UserState`, `TrialStateMask`, `TrialState`, ... |
| `protocolbuffers.SimObjectAttributes_pb2` | 162 | 648 | 2 | 98 | `RelationshipIndex`, `DATA_TYPE` |
| `protocolbuffers.SimsCustomOptions_pb2` | 0 | 0 | 0 | 0 | — |
| `protocolbuffers.Sims_pb2` | 68 | 310 | 21 | 82 | `MixerStateTypes`, `LoopingStates`, `Polarity`, ... |
| `protocolbuffers.SituationPersistence_pb2` | 14 | 82 | 1 | 5 | `GoalTrackerType` |
| `protocolbuffers.Situations_pb2` | 45 | 263 | 0 | 0 | — |
| `protocolbuffers.Social_pb2` | 35 | 146 | 2 | 17 | `SocialFeedItemType`, `SocialClusterMessageType` |
| `protocolbuffers.Sparse_pb2` | 3 | 14 | 1 | 3 | `FieldNumbers` |
| `protocolbuffers.Telemetry_pb2` | 5 | 17 | 1 | 7 | `Type` |
| `protocolbuffers.UI_pb2` | 122 | 650 | 21 | 77 | `BookCategoryDisplayType`, `HoverTipStyle`, `CanvasStateType`, ... |
| `protocolbuffers.UMMessage_pb2` | 2 | 2 | 0 | 0 | — |
| `protocolbuffers.VFX_pb2` | 3 | 19 | 3 | 6 | `VFXTransitionType`, `VFXStartTransitionType`, `VFXStopTransitionType` |
| `protocolbuffers.Vehicles_pb2` | 2 | 7 | 1 | 2 | `VehicleControlType` |
| `protocolbuffers.Venue_pb2` | 6 | 15 | 1 | 2 | `VetClinicOutfitType` |
| `protocolbuffers.WeatherSeasons_pb2` | 9 | 22 | 2 | 42 | `SeasonWeatherInterpolatedType`, `MoonPhase` |

---

## 5. Key Takeaways for OpenTS4-RS
- **Implementing the wire boundary is remarkably tractable:** Only **two** low-level native entrypoints carry simulation→client traffic (`_omega.send` and `_areaops.op_request`), both wrapped cleanly in `omega.py` / `areaops.py`.
- **The real surface area is the protobuf schema**, specifically `DistributorOps_pb2` (`248` msgs, `444` `Operation.Type` values), `UI_pb2` (`122` msgs), `GameplaySaveData_pb2` (`221` msgs), `SimObjectAttributes_pb2` (`162` msgs), and `Consts_pb2.MessageTypes` (`320` IDs).
- **`generated.zip` schemas are 100% cross-platform identical** in logic (`co_code` and `co_names`) between macOS and Windows for patch `1.130.87`.
