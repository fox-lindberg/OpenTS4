// src/runtime/py_shims/py_mod_world_native.cpp
//
// Clean-room native C-extension shims for _placement, _pathing, _buildbuy, _cas.
// Covers all 201 public function names, 21 types, and 119 integer constants
// observed in the live Sims 4 public modding API (probe_output/c_extensions.json).

#include "runtime/py_shims/py_shims.hpp"

#ifdef OPENTS4_ENABLE_PYTHON37

#define PY_SSIZE_T_CLEAN
#include <Python.h>

namespace opents4::runtime::py_shims {

namespace {

long long g_last_fence = 0;

PyObject* py_add_fence(PyObject*, PyObject*, PyObject*) {
    return PyLong_FromLongLong(++g_last_fence);
}

PyObject* py_get_last_fence(PyObject*, PyObject*, PyObject*) {
    return PyLong_FromLongLong(g_last_fence);
}

PyObject* py_none(PyObject*, PyObject*, PyObject*) { Py_RETURN_NONE; }
PyObject* py_false(PyObject*, PyObject*, PyObject*) { Py_RETURN_FALSE; }
PyObject* py_empty_list(PyObject*, PyObject*, PyObject*) { return PyList_New(0); }

PyObject* make_stub_type(const char* name) {
    (void)name;
    PyRun_SimpleString(
        "class _O4WorldStub:\n"
        "    def __init__(self, *a, **k): pass\n"
        "    def insert(self, *a, **k): return True\n"
        "    def remove(self, *a, **k): return True\n"
        "    def query(self, *a, **k): return []\n"
        "    def clear(self, *a, **k): pass\n"
    );
    PyObject* main_mod = PyImport_AddModule("__main__");
    return main_mod ? PyObject_GetAttrString(main_mod, "_O4WorldStub") : nullptr;
}

PyObject* py_get_quadtree(PyObject*, PyObject*, PyObject*) {
    PyObject* cls = make_stub_type("ObjectQuadTree");
    if (!cls) Py_RETURN_NONE;
    PyObject* inst = PyObject_CallObject(cls, nullptr);
    Py_DECREF(cls);
    return inst ? inst : Py_None;
}

// --- _placement (18 funcs, 10 types, 41 consts) ---
PyMethodDef g_placement_methods[] = {
    {"add_placement_footprint", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"generate_routing_goals_for_polygon", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_accurate_placement_footprint_polygon", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_height", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_surface_footprint_polygon", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_placement_footprint_bounds", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_placement_footprint_compound_polygon", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_placement_footprint_polygon", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_routing_footprint_polygon", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_sim_quadtree_for_zone", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_get_quadtree)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"has_object_surface_footprint", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"ray_intersects_placement_3d", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"remove_placement_footprint", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"surface_supports_object_placement", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"test_footprint_intersection", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"test_object_placement", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"validate_los_source_location", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"validate_sim_location", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_placement_mod = {PyModuleDef_HEAD_INIT, "_placement", "OpenTS4 _placement shim", -1, g_placement_methods, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__placement(void) {
    PyObject* mod = PyModule_Create(&g_placement_mod);
    if (!mod) return nullptr;
    PyModule_AddIntConstant(mod, "FGL_SEARCH_DATA_TYPE_FLAG_CONTAINS_ANYWHERE_CONSTRAINT", 8);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_DATA_TYPE_FLAG_CONTAINS_NOWHERE_CONSTRAINT", 7);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_DATA_TYPE_POLYGON", 2);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_DATA_TYPE_POLYGON_CONSTRAINT", 4);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_DATA_TYPE_RESTRICTION", 5);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_DATA_TYPE_ROUTING_CONTEXT", 6);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_DATA_TYPE_SCORING_FUNCTION", 3);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_DATA_TYPE_START_LOCATION", 1);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_DATA_TYPE_UNKNOWN", 0);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_FAIL_BUILDBUY_SYSTEM_UNAVAILABLE", 5);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_FAIL_CANNOT_LOCK_PATHPLANNER", 4);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_FAIL_CONTAINS_NOWHERE_CONSTRAINT", 14);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_FAIL_FAILED_RAYTEST_INTERSECTION", 15);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_FAIL_INCOMPATIBLE_RESULT_STRATEGY", 12);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_FAIL_INCOMPATIBLE_SEARCH_STRATEGY", 11);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_FAIL_INVALID_INPUT", 7);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_FAIL_INVALID_INPUT_OBJECT_ID", 10);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_FAIL_INVALID_INPUT_POLYGON", 9);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_FAIL_INVALID_INPUT_START_LOCATION", 8);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_FAIL_LOT_UNAVAILABLE", 6);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_FAIL_NO_GOALS_FOUND", 13);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_FAIL_PATHPLANNER_NOT_INITIALIZED", 3);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_FAIL_UNKNOWN", 16);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_IN_PROGRESS", 2);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_NOT_INITIALIZED", 1);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_RESULT_SUCCESS", 0);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_TYPE_NONE", 0);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_TYPE_ROUTING", 1);
    PyModule_AddIntConstant(mod, "FGL_SEARCH_TYPE_ROUTING_GOALS", 2);
    PyModule_AddIntConstant(mod, "GOAL_TYPE_BAD", 1);
    PyModule_AddIntConstant(mod, "GOAL_TYPE_FAILURE", 2);
    PyModule_AddIntConstant(mod, "GOAL_TYPE_GOOD", 0);
    PyModule_AddIntConstant(mod, "ITEMTYPE_GOAL", 7);
    PyModule_AddIntConstant(mod, "ITEMTYPE_GOAL_SLOT", 8);
    PyModule_AddIntConstant(mod, "ITEMTYPE_ROUTABLE_OBJECT_SURFACE", 32);
    PyModule_AddIntConstant(mod, "ITEMTYPE_ROUTE_GOAL_PENALIZER", 31);
    PyModule_AddIntConstant(mod, "ITEMTYPE_ROUTE_GOAL_SUPPRESSOR", 30);
    PyModule_AddIntConstant(mod, "ITEMTYPE_SIM_INTENDED_POSITION", 6);
    PyModule_AddIntConstant(mod, "ITEMTYPE_SIM_POSITION", 5);
    PyModule_AddIntConstant(mod, "ITEMTYPE_SIM_ROUTING_CONTEXT", 1);
    PyModule_AddIntConstant(mod, "ITEMTYPE_UNKNOWN", 0);
    if (PyObject* c = make_stub_type("FGLResult")) PyModule_AddObject(mod, "FGLResult", c);
    if (PyObject* c = make_stub_type("FGLResultStrategyDefault")) PyModule_AddObject(mod, "FGLResultStrategyDefault", c);
    if (PyObject* c = make_stub_type("FGLSearch")) PyModule_AddObject(mod, "FGLSearch", c);
    if (PyObject* c = make_stub_type("FGLSearchStrategyRouting")) PyModule_AddObject(mod, "FGLSearchStrategyRouting", c);
    if (PyObject* c = make_stub_type("FGLSearchStrategyRoutingGoals")) PyModule_AddObject(mod, "FGLSearchStrategyRoutingGoals", c);
    if (PyObject* c = make_stub_type("ObjectQuadTree")) PyModule_AddObject(mod, "ObjectQuadTree", c);
    if (PyObject* c = make_stub_type("ScoringFunctionAngular")) PyModule_AddObject(mod, "ScoringFunctionAngular", c);
    if (PyObject* c = make_stub_type("ScoringFunctionLinear")) PyModule_AddObject(mod, "ScoringFunctionLinear", c);
    if (PyObject* c = make_stub_type("ScoringFunctionPolygon")) PyModule_AddObject(mod, "ScoringFunctionPolygon", c);
    if (PyObject* c = make_stub_type("ScoringFunctionRadial")) PyModule_AddObject(mod, "ScoringFunctionRadial", c);
    return mod;
}

// --- _pathing (55 funcs, 9 types, 78 consts) ---
PyMethodDef g_pathing_methods[] = {
    {"add_fence", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_add_fence)), METH_VARARGS | METH_KEYWORDS, "Return next monotonic navmesh fence id"},
    {"add_footprint", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"add_portal", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"add_surface", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"estimate_distance_between_multiple_points", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"estimate_path_batch", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"flush_planner", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_actor_pitch_roll_at_location", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_blocked_ladder_portals", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_default_agent_extra_clearance_multiplier", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_default_agent_radius", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_default_discouragement_cost", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_default_obstacle_cost", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_default_traversal_cost", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_floor_to_ceiling_distance_at_location", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_footprint_polys", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_ladder_levels_and_height", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_last_fence", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_get_last_fence)), METH_VARARGS | METH_KEYWORDS, "Return last completed navmesh fence id"},
    {"get_min_agent_radius", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_portals_in_connectivity_path", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_stair_portal_key_mask", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_stair_portals", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_walkstyle_hash_from_resource", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_walkstyle_info", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_walkstyle_info_full", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_walkstyle_name_from_resource", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_walkstyle_property", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_world_bounds", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_world_center", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_world_size", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"has_walkstyle_info", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"invalidate_footprint", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"invalidate_navmesh", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"is_3d_point_indoors", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"is_portal_valid", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"is_position_in_surface_bounds", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"is_position_in_world_bounds", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"planner_build_id", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"planner_build_record", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"ray_test", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"ray_test_verbose", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"remove_footprint", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"remove_portal", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"remove_surface", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"set_default_agent_extra_clearance_multiplier", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"set_default_agent_radius", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"set_default_discouragement_cost", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"set_default_obstacle_cost", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"test_connectivity_batch", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"test_connectivity_permissions_for_handle", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"test_connectivity_pt_pt", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"test_point_placement_in_navmesh", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"test_polygon_placement_in_navmesh", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"update_portal_cost", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"update_portal_usage_penalty", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_pathing_mod = {PyModuleDef_HEAD_INIT, "_pathing", "OpenTS4 _pathing shim", -1, g_pathing_methods, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__pathing(void) {
    PyObject* mod = PyModule_Create(&g_pathing_mod);
    if (!mod) return nullptr;
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_OPTION_ALWAYS_RETURN_MINIMUM_DISTANCE", 8);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_OPTION_IGNORE_CONNECTIVITY_HANDLES", 2);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_OPTION_NO_NEAREST_VALID_POINT_SEARCH", 32);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_OPTION_RETURN_DISTANCE_FROM_FIRST_CONNECTION_FOUND", 4);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_OPTION_RETURN_DISTANCE_ON_FAIL", 1);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_OPTION_ZERO_DISTANCE_IS_OPTIMAL", 16);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_RESULT_ALL_GOAL_HANDLES_BLOCKED", 512);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_RESULT_ALL_START_HANDLES_BLOCKED", 32);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_RESULT_GOAL_LOCATION_BLOCKED", 256);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_RESULT_GOAL_LOCATION_INVALID", 128);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_RESULT_GOAL_SURFACE_INVALID", 64);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_RESULT_NO_CONNECTIVITY", 1024);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_RESULT_PATHPLANNER_NOT_INITIALIZED", 2);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_RESULT_START_LOCATION_BLOCKED", 16);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_RESULT_START_LOCATION_INVALID", 8);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_RESULT_START_SURFACE_INVALID", 4);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_RESULT_SUCCESS", 1);
    PyModule_AddIntConstant(mod, "ESTIMATE_PATH_RESULT_UNKNOWN_ERROR", 2048);
    PyModule_AddIntConstant(mod, "FAIL_PATH_TYPE_BUILD_BLOCKING", 2);
    PyModule_AddIntConstant(mod, "FAIL_PATH_TYPE_OBJECT_BLOCKING", 1);
    PyModule_AddIntConstant(mod, "FAIL_PATH_TYPE_UNKNOWN", 0);
    PyModule_AddIntConstant(mod, "FAIL_PATH_TYPE_UNKNOWN_BLOCKING", 3);
    PyModule_AddIntConstant(mod, "FOOTPRINT_DISCOURAGE_KEY_DEFAULT", 0);
    PyModule_AddIntConstant(mod, "FOOTPRINT_DISCOURAGE_KEY_LANDINGSTRIP", 1);
    PyModule_AddIntConstant(mod, "FOOTPRINT_KEY_DEFAULT", 3);
    PyModule_AddIntConstant(mod, "FOOTPRINT_KEY_OFF_LOT", 2);
    PyModule_AddIntConstant(mod, "FOOTPRINT_KEY_ON_LOT", 1);
    PyModule_AddIntConstant(mod, "FOOTPRINT_KEY_REQUIRE_FLOATING", 32);
    PyModule_AddIntConstant(mod, "FOOTPRINT_KEY_REQUIRE_LARGE_HEIGHT", 64);
    PyModule_AddIntConstant(mod, "FOOTPRINT_KEY_REQUIRE_LOW_HEIGHT", 1024);
    PyModule_AddIntConstant(mod, "FOOTPRINT_KEY_REQUIRE_MEDIUM_HEIGHT", 2048);
    PyModule_AddIntConstant(mod, "FOOTPRINT_KEY_REQUIRE_NO_CARRY", 4);
    PyModule_AddIntConstant(mod, "FOOTPRINT_KEY_REQUIRE_SMALL_HEIGHT", 8);
    PyModule_AddIntConstant(mod, "FOOTPRINT_KEY_REQUIRE_TINY_HEIGHT", 16);
    PyModule_AddIntConstant(mod, "FOOTPRINT_KEY_REQUIRE_WADING_DEEP", 4096);
    PyModule_AddIntConstant(mod, "FOOTPRINT_KEY_REQUIRE_WADING_MEDIUM", 8192);
    PyModule_AddIntConstant(mod, "FOOTPRINT_KEY_REQUIRE_WADING_SHALLOW", 16384);
    PyModule_AddIntConstant(mod, "FOOTPRINT_KEY_REQUIRE_WADING_VERY_SHALLOW", 32768);
    PyModule_AddIntConstant(mod, "FOOTPRINT_TYPE_BUILD", 4);
    PyModule_AddIntConstant(mod, "FOOTPRINT_TYPE_LANDING_STRIP", 2);
    PyModule_AddIntConstant(mod, "FOOTPRINT_TYPE_LOT", 3);
    PyModule_AddIntConstant(mod, "FOOTPRINT_TYPE_OBJECT", 6);
    PyModule_AddIntConstant(mod, "FOOTPRINT_TYPE_OVERRIDE", 7);
    PyModule_AddIntConstant(mod, "FOOTPRINT_TYPE_PATH", 5);
    PyModule_AddIntConstant(mod, "FOOTPRINT_TYPE_WORLD", 1);
    PyModule_AddIntConstant(mod, "GOAL_STATUS_BLOCKED", 256);
    PyModule_AddIntConstant(mod, "GOAL_STATUS_COMPONENT_DIFFERENT", 16);
    PyModule_AddIntConstant(mod, "GOAL_STATUS_CONNECTIVITY_GROUP_UNREACHABLE", 8);
    PyModule_AddIntConstant(mod, "GOAL_STATUS_DUPLICATE_GOAL", 4);
    PyModule_AddIntConstant(mod, "GOAL_STATUS_IMPASSABLE", 128);
    PyModule_AddIntConstant(mod, "GOAL_STATUS_INVALID_POINT", 2);
    PyModule_AddIntConstant(mod, "GOAL_STATUS_INVALID_SURFACE", 1);
    PyModule_AddIntConstant(mod, "GOAL_STATUS_LOWER_SCORE", 64);
    PyModule_AddIntConstant(mod, "GOAL_STATUS_NOTEVALUATED", 32);
    PyModule_AddIntConstant(mod, "GOAL_STATUS_PENDING", 0);
    PyModule_AddIntConstant(mod, "GOAL_STATUS_REJECTED_UNKNOWN", 512);
    PyModule_AddIntConstant(mod, "GOAL_STATUS_SUCCESS", 1024);
    PyModule_AddIntConstant(mod, "GOAL_STATUS_SUCCESS_LOCAL", 1024);
    PyModule_AddIntConstant(mod, "GOAL_STATUS_SUCCESS_TRIVIAL", 1024);
    PyModule_AddIntConstant(mod, "PATH_RESULT_FAIL_INVALID_START_POINT", 6);
    PyModule_AddIntConstant(mod, "PATH_RESULT_FAIL_INVALID_START_SURFACE", 5);
    PyModule_AddIntConstant(mod, "PATH_RESULT_FAIL_NO_GOALS", 4);
    PyModule_AddIntConstant(mod, "PATH_RESULT_FAIL_NO_PATH", 10);
    PyModule_AddIntConstant(mod, "PATH_RESULT_FAIL_PARTIAL_PATH", 9);
    PyModule_AddIntConstant(mod, "PATH_RESULT_FAIL_START_POINT_IN_IMPASSABLE_REGION", 7);
    PyModule_AddIntConstant(mod, "PATH_RESULT_FAIL_TOO_MANY_CYCLES", 8);
    PyModule_AddIntConstant(mod, "PATH_RESULT_SUCCESS_GLOBAL", 3);
    PyModule_AddIntConstant(mod, "PATH_RESULT_SUCCESS_LOCAL", 2);
    PyModule_AddIntConstant(mod, "PATH_RESULT_SUCCESS_TRIVIAL", 1);
    PyModule_AddIntConstant(mod, "PATH_RESULT_UNKNOWN", 0);
    PyModule_AddIntConstant(mod, "RAYCAST_HIT_TYPE_IMPASSABLE", 1);
    PyModule_AddIntConstant(mod, "RAYCAST_HIT_TYPE_LOS_IMPASSABLE", 2);
    PyModule_AddIntConstant(mod, "RAYCAST_HIT_TYPE_NONE", 0);
    PyModule_AddIntConstant(mod, "SPECIES_FLAG_RESERVE_INDEX", 0);
    PyModule_AddIntConstant(mod, "SURFACETYPE_OBJECT", 2);
    PyModule_AddIntConstant(mod, "SURFACETYPE_POOL", 3);
    PyModule_AddIntConstant(mod, "SURFACETYPE_UNKNOWN", 0);
    PyModule_AddIntConstant(mod, "SURFACETYPE_WORLD", 1);
    if (PyObject* c = make_stub_type("Destination")) PyModule_AddObject(mod, "Destination", c);
    if (PyObject* c = make_stub_type("Location")) PyModule_AddObject(mod, "Location", c);
    if (PyObject* c = make_stub_type("PathNode")) PyModule_AddObject(mod, "PathNode", c);
    if (PyObject* c = make_stub_type("PathNodeList")) PyModule_AddObject(mod, "PathNodeList", c);
    PyRun_SimpleString(
        "class _O4RoutingContext:\n"
        "    def __init__(self, agent_id=0, *a, **k):\n"
        "        self.agent_id = agent_id\n"
        "        self.key_mask = 0\n"
        "        self.agent_radius = 0.25\n"
        "        self.max_allowed_wading_depth = 0.0\n"
        "        self.min_allowed_wading_depth = 0.0\n"
        "        self.ignore_footprint_contour = False\n"
        "    def set_key_mask(self, mask, *a, **k): self.key_mask = mask\n"
        "    def get_key_mask(self): return self.key_mask\n"
        "    def set_discouragement_cost(self, *a, **k): pass\n"
        "    def set_obstacle_cost(self, *a, **k): pass\n"
        "    def set_traversal_cost(self, *a, **k): pass\n"
        "    def set_portal_key_mask(self, *a, **k): pass\n"
        "    def set_portal_cost_override(self, *a, **k): pass\n"
        "    def get_portal_key_mask(self): return 0\n"
        "    def clear_portal_cost_overrides(self): pass\n"
        "    def clone(self):\n"
        "        c = _O4RoutingContext(self.agent_id)\n"
        "        c.key_mask = self.key_mask\n"
        "        return c\n"
    );
    if (PyObject* mm = PyImport_AddModule("__main__")) {
        if (PyObject* c = PyObject_GetAttrString(mm, "_O4RoutingContext")) {
            Py_INCREF(c);
            PyModule_AddObject(mod, "PathPlanContext", c);
            PyModule_AddObject(mod, "RoutingContext", c);
        }
    }
    if (PyObject* c = make_stub_type("SurfaceIdentifier")) PyModule_AddObject(mod, "SurfaceIdentifier", c);
    if (PyObject* c = make_stub_type("connectivity_handle")) PyModule_AddObject(mod, "connectivity_handle", c);
    if (PyObject* c = make_stub_type("connectivity_handle_list")) PyModule_AddObject(mod, "connectivity_handle_list", c);
    return mod;
}

// --- _buildbuy (93 funcs, 0 types, 0 consts) ---
// Pass through the requested object definition GUID so DefinitionManager.get() loads real OBJD resources.
// Signature from build_buy.py: get_vetted_object_defn_guid(zone_id, obj_id, definition_id)
PyObject* py_bb_get_vetted_object_defn_guid(PyObject*, PyObject* args, PyObject* kw) {
    PyObject* def_id = nullptr;
    if (args && PyTuple_Size(args) >= 3) {
        def_id = PyTuple_GetItem(args, 2);
    } else if (args && PyTuple_Size(args) >= 2) {
        def_id = PyTuple_GetItem(args, 1);
    } else if (kw) {
        def_id = PyDict_GetItemString(kw, "obj_def_guid");
    }
    if (!def_id) {
        Py_RETURN_NONE;
    }
    Py_INCREF(def_id);
    return def_id;
}

PyMethodDef g_buildbuy_methods[] = {
    {"add_object_to_buildbuy_system", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"add_object_to_household_inventory", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"bb_force_exit", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"begin_update_floor_features", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"clear_venue_owner", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"conditional_layer_destroyed", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"copy_objectdata_to_household_inventory", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"disown_household_objects", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"end_update_floor_features", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"find_floor_feature", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"find_objects_in_household_inventory", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"generate_lot_waypoints", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_active_lot_decoration", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_all_block_polygons", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_block_id", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_current_venue", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_current_venue_config", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_current_venue_owner_id", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_floor_feature", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_furnished_lot_value", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_gig_end_tiles", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_gig_objects_added", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_gig_objects_deleted", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_gig_start_tiles", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_gig_tag_changes", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_gig_tags_added", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_gig_tags_removed", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_gig_tiles_changed", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_highest_level_allowed", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_household_inventory_value", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_location_plex_id", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_lowest_level_allowed", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_all_tags", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_and_style_all_tags", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_buy_category_flags", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_can_depreciate", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_catalog_description", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_catalog_name", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_data_in_household_inventory", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_decosize", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_has_tag", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_ids_in_household_inventory", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_is_deletable", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_or_style_has_tag", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_pack_by_key", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_placement_flags", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_object_slotset", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_plex_outline", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_plex_tile_count", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_pond_contours_for_wading_depth", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_pond_edges", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_pond_id", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_pool_edges", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_pool_polys", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_pool_size_at_location", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_portal_height_offset_threshold", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_replacement_object", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_room_id", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_stair_count", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_user_in_bb", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_variant_group_id", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_venue_tier", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_vetted_object_defn_guid", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_bb_get_vetted_object_defn_guid)), METH_VARARGS | METH_KEYWORDS, "Return requested definition GUID"},
    {"get_wall_contours", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_zones_cached_objects", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"has_any_objects_in_household_inventory", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"has_floor_at_location", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"has_floor_feature", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"has_zone_cached_objects", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"init_bb_force_exit", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"invalidate_object_location", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"is_household_inventory_available", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"is_location_natural_ground", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"is_location_outside", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"is_location_pool", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"list_floor_features", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"load_conditional_objects", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"mark_conditional_objects_loaded", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"object_exists_in_household_inventory", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"register_on_build_buy_wall_update_callback", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"remove_object_from_buildbuy_system", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"remove_object_from_household_inventory", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"request_season_weather_interpolation", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"reset_conditional_objects", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"scan_floor_features", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"set_active_lot_decoration", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"set_client_conditional_layer_active", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"set_floor_feature", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"set_plex_visibility", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"set_venue_owner_id", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"test_location_for_object", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"update_gameplay_unlocked_products", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"update_object_attributes", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_buildbuy_mod = {PyModuleDef_HEAD_INIT, "_buildbuy", "OpenTS4 _buildbuy shim", -1, g_buildbuy_methods, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__buildbuy(void) {
    PyObject* mod = PyModule_Create(&g_buildbuy_mod);
    if (!mod) return nullptr;
    return mod;
}

// --- _cas (35 funcs, 2 types, 0 consts) ---
PyMethodDef g_cas_methods[] = {
    {"age_up_sim", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"apply_siminfo_override", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"caspart_has_tag", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"change_bodytype_level", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"dump_active_modifiers", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"generate_household", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"generate_merged_outfit", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"generate_occult_siminfo", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"generate_offspring", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"generate_random_siminfo", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_buffs_from_part_ids", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_caspart_bodytype", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_caspart_gender_compatible", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_caspart_hide_occult_flags", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_catalog_casparts_by_bodytype", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"get_tags_from_outfit", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_empty_list)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"is_duplicate_merged_outfit", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"is_online_entitled", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_false)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"randomize_caspart", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"randomize_caspart_list", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"randomize_part_color", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"randomize_skintone_from_tags", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"relgraph_add_child", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"relgraph_cull", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"relgraph_get", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"relgraph_get_genealogy", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"relgraph_set", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"relgraph_set_edge", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"relgraph_set_engagement", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"relgraph_set_marriage", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"relgraph_set_steady", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"remove_caspart", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"remove_caspart_by_bodytype", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"revert_modifiers_override", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {"set_caspart", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_none)), METH_VARARGS | METH_KEYWORDS, "Shim"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_cas_mod = {PyModuleDef_HEAD_INIT, "_cas", "OpenTS4 _cas shim", -1, g_cas_methods, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__cas(void) {
    PyObject* mod = PyModule_Create(&g_cas_mod);
    if (!mod) return nullptr;
    PyRun_SimpleString(
        "class _O4CasOutfitData:\n"
        "    def __init__(self, *a, **k):\n"
        "        self.part_ids = []\n"
        "        self.body_types = []\n"
        "        self.part_hashes = []\n"
        "        self.outfit_flags = 0\n"
        "        self.outfit_flags_high = 0\n"
        "        self.title = ''\n"
        "        self.match_hair_style = False\n"
        "class _O4CasSimInfo:\n"
        "    def __init__(self, *a, **k):\n"
        "        self.outfit_type_and_index = (0, 0)\n"
        "        self.sim_id = 0\n"
        "        self.first_name = ''\n"
        "        self.last_name = ''\n"
        "        self.packed_pronouns = ''\n"
        "        self.first_name_key = 0\n"
        "        self.last_name_key = 0\n"
        "        self.full_name_key = 0\n"
        "        self.age = 0\n"
        "        self.gender = 0\n"
        "        self.species = 1\n"
        "        self.extended_species = 1\n"
        "        self.voice_pitch = 0.0\n"
        "        self.voice_actor = 0\n"
        "        self.voice_effect = 0\n"
        "        self.skin_tone = 0\n"
        "        self.skin_tone_val_shift = 0.0\n"
        "        self.physique = ''\n"
        "        self.facial_attributes = b''\n"
        "        self.genetic_data = b''\n"
        "        self.pelt_layers = b''\n"
        "        self.flags = 0\n"
        "        self.base_trait_ids = []\n"
        "        self.outfits = b''\n"
        "        self.mannequin_id = 0\n"
        "        self.breed_name = ''\n"
        "        self.breed_name_key = 0\n"
        "        self.rig_key = 0\n"
        "        self.custom_texture = 0\n"
        "        self.fix_bad_ids = False\n"
        "    def load_outfits(self, *a, **k): pass\n"
        "    def save_outfits(self, *a, **k): return b''\n"
        "    def has_outfit(self, *a, **k): return False\n"
        "    def get_outfit_ids(self, *a, **k): return []\n"
        "    def set_outfit_dirty(self, *a, **k): pass\n"
        "    def clear_outfit_dirty(self, *a, **k): pass\n"
        "    def get_outfit_dirty(self, *a, **k): return False\n"
        "    def get_outfit_parts(self, *a, **k): return ((), ())\n"
        "    def get_outfit_flags(self, *a, **k): return 0\n"
        "    def set_outfit_flags(self, *a, **k): pass\n"
        "    def set_current_outfit(self, oti, *a, **k):\n"
        "        self.outfit_type_and_index = tuple(oti) if hasattr(oti, '__iter__') else (int(oti), 0)\n"
        "    def get_current_outfit(self): return self.outfit_type_and_index\n"
        "    def add_outfit(self, *a, **k): return _O4CasOutfitData()\n"
        "    def remove_outfit(self, *a, **k): pass\n"
        "    def generate_outfit(self, *a, **k): return False\n"
        "    def get_outfit(self, *a, **k): return _O4CasOutfitData()\n"
        "    def generate_merged_outfit(self, *a, **k): pass\n"
        "    def generate_merged_outfits_for_category(self, *a, **k): pass\n"
        "    def get_outfits_in_category(self, *a, **k): return ()\n"
        "    def update_gender_for_traits(self, *a, **k): pass\n"
        "    def update_part_ids(self, *a, **k): pass\n"
        "    def resolve_skintone_helper(self, *a, **k): pass\n"
        "    def __getattr__(self, name): return 0\n"
    );
    PyObject* main_mod = PyImport_AddModule("__main__");
    if (main_mod) {
        if (PyObject* c = PyObject_GetAttrString(main_mod, "_O4CasOutfitData")) PyModule_AddObject(mod, "OutfitData", c);
        if (PyObject* c = PyObject_GetAttrString(main_mod, "_O4CasSimInfo")) PyModule_AddObject(mod, "SimInfo", c);
    }
    return mod;
}

} // namespace

bool register_world_native_shims() {
    return PyImport_AppendInittab("_placement", &PyInit__placement) != -1 &&
           PyImport_AppendInittab("_pathing", &PyInit__pathing) != -1 &&
           PyImport_AppendInittab("_buildbuy", &PyInit__buildbuy) != -1 &&
           PyImport_AppendInittab("_cas", &PyInit__cas) != -1;
}

} // namespace opents4::runtime::py_shims

#endif
