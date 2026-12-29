# The Sims 4 Compiled Cython Gameplay Extensions (Patch `1.130.87`)

Read-only inventory of EA's **4** Cython-compiled Python gameplay extensions across Windows (`_x64.pyd`) and macOS (`.dylib`), cross-referenced against `Gameplay/*.zip`.

**Tool:** [inspect_cython_exts.py](file:///Users/kyle/OpenTS4-RS/tools/inspect_cython_exts.py) (strictly read-only)

**Targets inspected:**
- Windows: `~/OpenTS4-RS/iwin/The Sims 4/Game/Bin/Python/DLLs/`
- macOS: `/Applications/EA Games/The Sims 4.app/Contents/Frameworks/lib-dynload/`
- Gameplay archives: `~/OpenTS4-RS/iwin/The Sims 4/Data/Simulation/Gameplay/` (`base.zip`, `core.zip`, `simulation.zip`)

---

## 1. Binary Inventory & Exports

All 3 main gameplay extensions are compiled with **Cython `0.29.21`** (`_cython_0_29_21`) directly from their `.py` source files (not separate `.pyx` files).

| Module | Windows Size (`.pyd`) | macOS Size (`.dylib`, universal) | Windows Exports | macOS Exports (`arm64`) | Cython Version |
|---|---:|---:|---|---|---|
| `cython_utils` | `31,088` B | `139,904` B | `PyInit_cython_utils` | `_PyInit_cython_utils`, `___pyx_module_is_main_cython_utils` | *(tiny canary)* |
| `interactions.constraints` | `1,855,856` B | `4,878,032` B | `PyInit_constraints` | `_PyInit_constraints`, `___pyx_module_is_main_interactions__constraints` | `0.29.21` |
| `postures.posture_graph` | `1,774,448` B | `5,758,864` B | `PyInit_posture_graph` | `_PyInit_posture_graph`, `___pyx_module_is_main_postures__posture_graph` | `0.29.21` |
| `postures.posture_specs` | `440,688` B | `1,329,776` B | `PyInit_posture_specs` | `_PyInit_posture_specs`, `___pyx_module_is_main_postures__posture_specs`, `___pyx_f_8postures_13posture_specs_28PostureOperationPickUpObject_apply`, `___pyx_f_8postures_13posture_specs_28PostureOperationPickUpObject_apply__pyx_wrap_1` | `0.29.21` |

> **Why the 2 extra exports in `posture_specs.dylib`?** Those are Cython-generated `cpdef`/`cdef` fast-call entrypoints (`PostureOperationPickUpObject_apply` and its wrapper) left externally visible in the Mach-O symbol table on macOS.

---

## 2. Pure-Python Fallback / Companion Packaging

**All 4 modules still ship their complete pure-Python `.pyc` equivalents inside `simulation.zip`:**

| Archive Entry | `.pyc` Size | Role |
|---|---:|---|
| `simulation.zip:cython_utils.pyc` | `506` B | Runtime canary (`cython.compiled` log message) + `from postures.posture_specs import *` + `cython_utils_ph` |
| `simulation.zip:interactions/constraints.pyc` | `164,879` B | Full pure-Python fallback/source matching the compiled `.pyd`/`.dylib` |
| `simulation.zip:postures/posture_graph.pyc` | `154,634` B | Full pure-Python fallback/source matching the compiled `.pyd`/`.dylib` |
| `simulation.zip:postures/posture_specs.pyc` | `54,261` B | Full pure-Python fallback/source matching the compiled `.pyd`/`.dylib` |

*(Because `lib-dynload/` / `Python/DLLs/` take precedence on `sys.path`, the game runs the native Cython binaries at runtime — while `simulation.zip` preserves the full pure-Python logic for fallback/modding/analysis.)*

---

## 3. Python ↔ Cython Dependency Map

| Module | Importing Py Modules | Total Import Sites | Key Subsystems / Importers |
|---|---:|---:|---|
| **`interactions.constraints`** | **`118`** | **`140`** | Spatial constraint solving across `animation.*`, `autonomy.autonomy_modes`, `broadcasters.broadcaster`, `carry.*`, `crafting.crafting_interactions`, etc. |
| **`postures.posture_specs`** | **`29`** | **`32`** | Posture specs & carry/pickup ops across `carry.*`, `crafting.crafting_interactions`, `interactions.base.interaction`, `interactions.base.super_interaction`, `interactions.constraints`, `objects.components.*`, `cython_utils` |
| **`postures.posture_graph`** | **`13`** | **`16`** | Posture transition graph & A* pathing across `postures.transition`, `postures.transition_sequence`, `interactions.base.super_interaction`, `interactions.base.picker_interaction`, `objects.game_object`, `objects.terrain`, `routing.waypoints.waypoint_generator`, `services.__init__` |
| **`cython_utils`** | **`1`** | **`1`** | Only imported by `postures.posture_graph` |

---

## 4. Extracted Class & Domain Highlights

- **`interactions.constraints`:** `Constraint`, `ConstraintSet`, `Nowhere`, `CarryPathConstraint`, `PortalConstraint`, `PostureConstraint`, `PostureConstraintFactory`, `ConstraintCostArcLength`, `ConstraintCostCircleDist`, `ConstraintCostLineDist`, `ConstraintGoalGenerationFunctionIdealRadius`, `EdgeConstraints`, `ConstraintLiability`, `ConstraintMixin`, `GeometryIncompatibleAnywhere`, `PostureManifest`, `PostureAspectSurface`.
- **`postures.posture_graph`:** `PostureGraphService`, `PostureGraph`, `PostureNode`, `NodeData`, `NodeData_create`, `EdgeInfo`, `PostureScoring`, `PostureGraphError`, `PostureGraphMiddlePathError`, `SegmentedPath`, `CompleteSegmentedPath`, `on_enter_buildbuy`, `on_exit_buildbuy`.
- **`postures.posture_specs`:** `PostureAspectBody` (`_create`/`_eq_imp`/`_hash_imp`), `PostureAspectCarry` (`_create`/`_eq_imp`/`_hash_imp`), `PostureAspectSurface` (`_create`/`_eq_imp`/`_hash_imp`), `PostureOperationPickUpObject`, `PostureOperationBodyTransition`, `PostureOperationForgetSurface`, `CarrySystemInventoryTarget`, `CarrySystemRuntimeSlotTarget`, `CarrySystemTerrainTarget`.
- **`cython_utils`:** Pure compile-state logger (`CythonUtils`: `"CYTHON cython_utils is imported!"` vs. `"Pure Python cython_utils is imported!"`) + wildcard re-export of `postures.posture_specs`.

---

## 5. Takeaways for OpenTS4-RS
- **No need to reverse-engineer Cython machine code:** Because `simulation.zip` ships the exact pure-Python `.pyc` files for all 4 modules, OpenTS4-RS can read the full semantics directly from Python bytecode and re-implement only the hot paths in Rust if needed.
- **Hotspot priority:** `interactions.constraints` (`118` importing modules) is by far the widest dependency, followed by `postures.posture_specs` (`29`) and `postures.posture_graph` (`13`).
