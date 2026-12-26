# OpenTS4 Architecture Graph

Clean-room C++20 engine blueprint derived from live read-only introspection of *The Sims 4* `1.130.87.1220` (`probe_output/`).

> No Maxis code is copied or required; every module below maps to a public contract observed at runtime.

## 1. High-Level Dependency Graph

```mermaid
flowchart TD
    subgraph L0["Layer 0: Foundation (C++20)"]
        HASH["opents4_hash (_hashutil: FNV-24/32/64)"]
        MATH["opents4_math (_math, _geometry)"]
        LOG["opents4_trace (_trace, _perf_api, _profiler)"]
    end
    subgraph L1["Layer 1: Assets & Resources (C++20)"]
        DBPF["opents4_dbpf (DBPF 2.1 reader, zlib/refpack)"]
        RES["opents4_resourceman (_resourceman: TGI + Delta layering)"]
        STBL["opents4_stbl (Strings_*.package lookup)"]
    end
    subgraph L2["Layer 2: Protocol & Persistence (C++20)"]
        PB["Protobuf Layer (57 modules / 1,432 msgs)"]
        OMEGA["opents4_omega (_omega.send message bus)"]
        PERSIST["opents4_persistence (_persistence_module/primitives)"]
        CMD["opents4_commands (_commands registry)"]
    end
    subgraph L3["Layer 3: World & Simulation Host (C++20)"]
        ZONE["opents4_zone (_zone, _lot, _terrain)"]
        SPATIAL["opents4_spatial (_footprints, _placement, _pathing, _line_of_sight)"]
        PY["Embedded Script Host (optional Python 3.7 or clean-room sim)"]
    end
    subgraph L4["Layer 4: Client Shell (C++20)"]
        APP["App Shell (window, input, audio, Metal/Vulkan)"]
        BB["Build/Buy & CAS (_buildbuy, _cas, _animation)"]
    end
    HASH --> RES
    MATH --> SPATIAL
    LOG --> RES
    DBPF --> RES
    RES --> STBL
    RES --> PERSIST
    PB --> OMEGA
    PB --> PERSIST
    RES --> ZONE
    SPATIAL --> ZONE
    OMEGA --> APP
    PERSIST --> ZONE
    CMD --> PY
    ZONE --> PY
    ZONE --> BB
    BB --> APP
```

## 2. Native Module Map (33 Observed EA/Sims 4 Modules)

### Phase 1 — Foundation & Data

| Module | Attrs | Responsibility |
| :--- | ---: | :--- |
| `_hashutil` | 14 | FNV-24/32/64 hashing + optional keyname reverse-lookup |
| `_math` | 15 | Vec/Quat/Transform/Curve math primitives |
| `_geometry` | 23 | Polygon, QuadTree, bounding volumes, intersection tests |
| `_common_types` | 219 | Pack ID enum and shared engine constants |
| `_resourceman` | 59 | DBPF 2.1 archive reader, TGI lookup, delta layering |
| `_trace` | 26 | Structured logging & trace channels |

### Phase 2 — Persistence & Protocol

| Module | Attrs | Responsibility |
| :--- | ---: | :--- |
| `_net_proto2___python` | 11 | Protobuf wire runtime bridge |
| `_persistence_module` | 4 | Save/load orchestration |
| `_persistence_primitives` | 7 | DATA/DONE/PersistVersion framing |
| `_omega` | 4 | Simulation -> Client protobuf message dispatch |
| `_commands` | 10 | Console command registry & dispatcher |
| `_filemonitor` | 17 | Hot-reload file watcher (optional in v1) |
| `_perf_api` | 7 | Performance counters (stubbable) |
| `_profiler` | 8 | Profiler hooks (stubbable) |
| `_telemetry` | 4 | No-op telemetry sink |
| `_profanity_filter` | 5 | String filter stub/impl |
| `_pythonutils` | 7 | Misc Python runtime helpers |
| `_sims4_collections` | 5 | Optimized collection helpers |
| `_mdz` | 4 | Multi-zone session lookup stub |
| `_debugvis` | 5 | Debug visualization layer |
| `_tracemalloc` | 12 | Python memory tracing (stdlib) |

### Phase 3 — World, Lot & Spatial

| Module | Attrs | Responsibility |
| :--- | ---: | :--- |
| `_zone` | 28 | Zone lifecycle, lot IDs, pack entitlement queries |
| `_lot` | 5 | Lot geometry & bounds |
| `_terrain` | 15 | Heightmap & terrain queries |
| `_footprints` | 4 | Footprint polygons & collision |
| `_placement` | 73 | Object placement solver |
| `_line_of_sight` | 4 | Visibility / raycast checks |
| `_pathing` | 145 | Navmesh & routing solver |
| `_areaops` | 17 | Area RPC ops & GSI hooks |

### Phase 4 — Gameplay & Presentation

| Module | Attrs | Responsibility |
| :--- | ---: | :--- |
| `_buildbuy` | 96 | Build/Buy placement & lot editing |
| `_cas` | 40 | Create-A-Sim part & outfit assembly |
| `_animation` | 49 | Clip / ASM playback hooks |
| `_kingdom` | 8 | Pack-specific kingdom helpers |

## 3. Protobuf Schema Summary

- **Modules**: `57` (0 errors)
- **Top-level messages**: `1432`

| Module | Messages | Proto File |
| :--- | ---: | :--- |
| `DistributorOps_pb2` | 248 | `DistributorOps.proto` |
| `GameplaySaveData_pb2` | 221 | `GameplaySaveData.proto` |
| `SimObjectAttributes_pb2` | 162 | `SimObjectAttributes.proto` |
| `UI_pb2` | 122 | `UI.proto` |
| `Sims_pb2` | 68 | `Sims.proto` |
| `Dialog_pb2` | 60 | `Dialog.proto` |
| `FileSerialization_pb2` | 60 | `FileSerialization.proto` |
| `Business_pb2` | 55 | `Business.proto` |
| `Exchange_pb2` | 53 | `Exchange.proto` |
| `Situations_pb2` | 45 | `Situations.proto` |
| `Social_pb2` | 35 | `Social.proto` |
| `Routing_pb2` | 26 | `Routing.proto` |
| `Commodities_pb2` | 23 | `Commodities.proto` |
| `Events_pb2` | 17 | `Events.proto` |
| `S4Common_pb2` | 17 | `S4Common.proto` |
| `CustomSchedule_pb2` | 16 | `CustomSchedule.proto` |

## 4. Top Tuning & Resource Type IDs (Live Count)

| Type Name | Type ID | Loaded | Manager Class |
| :--- | :--- | ---: | :--- |
| `INTERACTION` | `0xe882d22f` | 39,641 | `InteractionInstanceManager` |
| `ACTION` | `0x0c772e27` | 30,671 | `InstancedClassManager` |
| `BUFF` | `0x6017e896` | 20,941 | `InstancedClassManager` |
| `OBJECT_STATE` | `0x5b02819e` | 12,063 | `InstancedClassManager` |
| `SNIPPET` | `0x7df2169c` | 10,136 | `InstanceManager` |
| `ANIMATION` | `0xee17c6ad` | 8,338 | `InstancedClassManager` |
| `RECIPE` | `0xeb97f823` | 8,100 | `InstancedClassManager` |
| `OBJECT` | `0xb61de6b4` | 7,042 | `DefinitionManager` |
| `STATISTIC` | `0x339bc5bd` | 5,376 | `StatisticInstanceManager` |
| `SITUATION_GOAL` | `0x598f28e7` | 4,498 | `InstancedClassManager` |
| `TRAIT` | `0xcb5fddc7` | 3,728 | `InstancedClassManager` |
| `OBJECTIVE` | `0x0069453e` | 3,479 | `InstancedClassManager` |
| `SITUATION` | `0xfbc3aeeb` | 2,412 | `InstanceManager` |
| `ROLE_STATE` | `0x0e4d15fb` | 2,292 | `InstancedClassManager` |
| `ASPIRATION` | `0x28b64675` | 2,075 | `AspirationInstanceManager` |
| `SITUATION_JOB` | `0x9c07855f` | 1,829 | `InstancedClassManager` |
| `SIM_FILTER` | `0x6e0dda9f` | 1,645 | `InstancedClassManager` |
| `PIE_MENU_CATEGORY` | `0x03e9d964` | 1,494 | `InstanceManager` |
| `BROADCASTER` | `0xdebafb73` | 1,482 | `InstancedClassManager` |
| `DRAMA_NODE` | `0x2553f435` | 1,442 | `InstanceManager` |

## 5. Proposed C++20 Repository Layout

```text
OpenTS4/
├── CMakeLists.txt
├── docs/
│   └── architecture_graph.md
├── probe_output/              # Live read-only snapshots (gitignored)
├── tools/
│   ├── ts4_probe/             # Python 3.7 introspection mod
│   └── dbpf_inspect/          # CLI inspector for .package files
├── src/
│   ├── core/                  # hash, math, geometry, trace
│   ├── assets/                # dbpf, resourceman, stbl
│   ├── protocol/              # omega, persistence, commands
│   └── world/                 # zone, lot, terrain, spatial
└── tests/                     # Unit & fixture tests
```
