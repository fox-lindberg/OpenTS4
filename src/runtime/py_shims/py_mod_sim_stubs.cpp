// src/runtime/py_shims/py_mod_sim_stubs.cpp
//
// Clean-room native C-extension shims for higher-level simulation modules
// imported by server, zone, objects, and sims packages:
//   _collection_utils, _action_primitive, _primitive, _guid, _sim_irq,
//   _social_module, _tuning, _footprints, _line_of_sight, _kingdom,
//   _areaops, _zone.

#include "runtime/py_shims/py_shims.hpp"

#ifdef OPENTS4_ENABLE_PYTHON37

#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include <atomic>

namespace opents4::runtime::py_shims {

namespace {

std::atomic<unsigned long long> g_next_guid{1};

PyObject* py_none(PyObject*, PyObject*) { Py_RETURN_NONE; }
PyObject* py_false(PyObject*, PyObject*) { Py_RETURN_FALSE; }
PyObject* py_zero(PyObject*, PyObject*) { return PyLong_FromLong(0); }
PyObject* py_zero_float(PyObject*, PyObject*) { return PyFloat_FromDouble(0.0); }
PyObject* py_empty_list(PyObject*, PyObject*) { return PyList_New(0); }

PyObject* py_gen_guid(PyObject*, PyObject*) {
    return PyLong_FromUnsignedLongLong(g_next_guid.fetch_add(1, std::memory_order_relaxed));
}

PyObject* py_dict_match(PyObject*, PyObject* args) {
    PyObject* a = nullptr;
    PyObject* b = nullptr;
    if (!PyArg_ParseTuple(args, "OO", &a, &b)) return nullptr;
    if (!PyDict_Check(a) || !PyDict_Check(b)) Py_RETURN_FALSE;
    PyObject* key = nullptr;
    PyObject* va = nullptr;
    Py_ssize_t pos = 0;
    while (PyDict_Next(a, &pos, &key, &va)) {
        PyObject* vb = PyDict_GetItem(b, key);
        if (vb != nullptr) {
            const int eq = PyObject_RichCompareBool(va, vb, Py_EQ);
            if (eq < 0) return nullptr;
            if (eq == 0) Py_RETURN_FALSE;
        }
    }
    Py_RETURN_TRUE;
}

PyObject* make_stub_class(const char* name) {
    PyRun_SimpleString(
        "class _O4SimStub:\n"
        "    def __init__(self, *a, **k): pass\n"
    );
    PyObject* main_mod = PyImport_AddModule("__main__");
    (void)name;
    return main_mod ? PyObject_GetAttrString(main_mod, "_O4SimStub") : nullptr;
}

// --- _collection_utils ---
PyMethodDef g_cu_methods[] = {
    {"dictionary_intersection_values_match", py_dict_match, METH_VARARGS, "Match shared dict values"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_cu_mod = {PyModuleDef_HEAD_INIT, "_collection_utils", "OpenTS4 shim", -1, g_cu_methods, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__collection_utils(void) { return PyModule_Create(&g_cu_mod); }

// --- _guid ---
PyMethodDef g_guid_methods[] = {
    {"generate_s4guid", py_gen_guid, METH_NOARGS, "Generate monotonic S4GUID"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_guid_mod = {PyModuleDef_HEAD_INIT, "_guid", "OpenTS4 shim", -1, g_guid_methods, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__guid(void) { return PyModule_Create(&g_guid_mod); }

// --- _sim_irq ---
PyMethodDef g_irq_methods[] = {
    {"handle_sim_irq", py_none, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_irq_mod = {PyModuleDef_HEAD_INIT, "_sim_irq", "OpenTS4 shim", -1, g_irq_methods, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__sim_irq(void) { return PyModule_Create(&g_irq_mod); }

// --- _social_module ---
PyMethodDef g_social_methods[] = {
    {"post_wall", py_none, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_social_mod = {PyModuleDef_HEAD_INIT, "_social_module", "OpenTS4 shim", -1, g_social_methods, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__social_module(void) { return PyModule_Create(&g_social_mod); }

// --- _action_primitive ---
PyMethodDef g_ap_methods[] = {
    {"factory", py_none, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_ap_mod = {PyModuleDef_HEAD_INIT, "_action_primitive", "OpenTS4 shim", -1, g_ap_methods, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__action_primitive(void) {
    PyObject* mod = PyModule_Create(&g_ap_mod);
    if (!mod) return nullptr;
    PyModule_AddIntConstant(mod, "ERROR", -1);
    PyModule_AddIntConstant(mod, "DONE", 0);
    PyModule_AddIntConstant(mod, "DATA", 1);
    PyModule_AddIntConstant(mod, "INFO", 2);
    PyModule_AddIntConstant(mod, "ACTION_UPDATE_FAMILY_MONEY", 998769412);
    PyModule_AddIntConstant(mod, "ACTION_LOADSIM", 1361564850);
    PyModule_AddIntConstant(mod, "ACTION_SAVESIM", 1667635678);
    PyModule_AddObject(mod, "ACTION_LOADHOUSEHOLD", PyLong_FromUnsignedLong(2816140318u));
    PyModule_AddObject(mod, "ACTION_LOADSIMS_BY_ZONE", PyLong_FromUnsignedLong(3058864491u));
    PyModule_AddObject(mod, "ACTION_UPDATE_FAMILY_LAST_ACTIVE_SIM", PyLong_FromUnsignedLong(3316796291u));
    return mod;
}

// --- _primitive ---
PyModuleDef g_prim_mod = {PyModuleDef_HEAD_INIT, "_primitive", "OpenTS4 shim", -1, nullptr, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__primitive(void) {
    PyObject* mod = PyModule_Create(&g_prim_mod);
    if (!mod) return nullptr;
    PyModule_AddIntConstant(mod, "STATUS_INITIAL", 0);
    PyModule_AddIntConstant(mod, "STATUS_STARTED", 1);
    PyModule_AddIntConstant(mod, "STATUS_STOP_REQUESTED", 2);
    PyModule_AddIntConstant(mod, "STATUS_STOPPING", 3);
    PyModule_AddIntConstant(mod, "STATUS_STOPPED", 4);
    if (PyObject* cls = make_stub_class("primitive_wrapper")) PyModule_AddObject(mod, "primitive_wrapper", cls);
    return mod;
}

// --- _tuning ---
PyMethodDef g_tuning_methods[] = {
    {"is_binary_merged_tuning", py_false, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_tuning_mod = {PyModuleDef_HEAD_INIT, "_tuning", "OpenTS4 shim", -1, g_tuning_methods, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__tuning(void) {
    PyObject* mod = PyModule_Create(&g_tuning_mod);
    if (!mod) return nullptr;
    for (const char* n : {"BinaryTuning", "BinaryTuningElement", "BinaryTuningElementIterator"}) {
        if (PyObject* cls = make_stub_class(n)) PyModule_AddObject(mod, n, cls);
    }
    return mod;
}

// --- _footprints ---
PyModuleDef g_fp_mod = {PyModuleDef_HEAD_INIT, "_footprints", "OpenTS4 shim", -1, nullptr, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__footprints(void) {
    PyObject* mod = PyModule_Create(&g_fp_mod);
    if (!mod) return nullptr;
    if (PyObject* cls = make_stub_class("PolygonFootprint")) PyModule_AddObject(mod, "PolygonFootprint", cls);
    return mod;
}

// --- _line_of_sight ---
PyModuleDef g_los_mod = {PyModuleDef_HEAD_INIT, "_line_of_sight", "OpenTS4 shim", -1, nullptr, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__line_of_sight(void) {
    PyObject* mod = PyModule_Create(&g_los_mod);
    if (!mod) return nullptr;
    if (PyObject* cls = make_stub_class("_LineOfSight")) PyModule_AddObject(mod, "_LineOfSight", cls);
    return mod;
}

// --- _kingdom ---
PyMethodDef g_kingdom_methods[] = {
    {"refresh_sims", py_none, METH_VARARGS, "Stub"},
    {"sim_death_or_abdicate", py_none, METH_VARARGS, "Stub"},
    {"sim_rejoined", py_none, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_kingdom_mod = {PyModuleDef_HEAD_INIT, "_kingdom", "OpenTS4 shim", -1, g_kingdom_methods, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__kingdom(void) {
    PyObject* mod = PyModule_Create(&g_kingdom_mod);
    if (!mod) return nullptr;
    for (const char* n : {"KingdomNeighborhood", "KingdomSim"}) {
        if (PyObject* cls = make_stub_class(n)) PyModule_AddObject(mod, n, cls);
    }
    return mod;
}

// --- _areaops ---
PyMethodDef g_areaops_methods[] = {
    {"accept_invitation", py_none, METH_VARARGS, "Stub"},
    {"cancel_invitation", py_none, METH_VARARGS, "Stub"},
    {"load_gsi", py_none, METH_VARARGS, "Stub"},
    {"op_profile_enable", py_none, METH_VARARGS, "Stub"},
    {"op_profile_pbenable", py_none, METH_VARARGS, "Stub"},
    {"op_profile_pbwrap", py_none, METH_VARARGS, "Stub"},
    {"op_profile_screen", py_none, METH_VARARGS, "Stub"},
    {"op_request", py_none, METH_VARARGS, "Stub"},
    {"query_invitations", py_empty_list, METH_VARARGS, "Stub"},
    {"reject_invitation", py_none, METH_VARARGS, "Stub"},
    {"save_gsi", py_none, METH_VARARGS, "Stub"},
    {"send_cohab_invitation", py_none, METH_VARARGS, "Stub"},
    {"send_relationship_handshake", py_none, METH_VARARGS, "Stub"},
    {"trigger_assert", py_none, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_areaops_mod = {PyModuleDef_HEAD_INIT, "_areaops", "OpenTS4 shim", -1, g_areaops_methods, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__areaops(void) { return PyModule_Create(&g_areaops_mod); }

PyObject* py_true(PyObject*, PyObject*) { Py_RETURN_TRUE; }

// Clean-room pack availability check; allows enum defaults across installed pack slots.
PyObject* py_zone_pack_available(PyObject*, PyObject* args) {
    long pack_id = -1;
    if (PyArg_ParseTuple(args, "l", &pack_id)) {
        if (pack_id >= 0) Py_RETURN_TRUE;
    } else {
        PyErr_Clear();
    }
    Py_RETURN_FALSE;
}

// --- _zone ---
PyMethodDef g_zone_methods[] = {
    {"add_sim", py_none, METH_VARARGS, "Stub"},
    {"create_venue", py_none, METH_VARARGS, "Stub"},
    {"get_building_type", py_zero, METH_VARARGS, "Stub"},
    {"get_eco_footprint_value", py_zero_float, METH_VARARGS, "Stub"},
    {"get_hide_from_lot_picker", py_false, METH_VARARGS, "Stub"},
    {"get_house_description_id", py_zero, METH_VARARGS, "Stub"},
    {"get_is_eco_footprint_compatible_for_world_description", py_false, METH_VARARGS, "Stub"},
    {"get_lot_description_id", py_zero, METH_VARARGS, "Stub"},
    {"get_rent", py_zero, METH_VARARGS, "Stub"},
    {"get_signed_lease_length", py_zero, METH_VARARGS, "Stub"},
    {"get_world_and_lot_description_id_from_zone_id", py_none, METH_VARARGS, "Stub"},
    {"get_world_description_id", py_zero, METH_VARARGS, "Stub"},
    {"get_world_id", py_zero, METH_VARARGS, "Stub"},
    {"has_entitlement", py_false, METH_VARARGS, "Stub"},
    {"invite_sims_to_zone", py_none, METH_VARARGS, "Stub"},
    {"is_available_pack", py_zone_pack_available, METH_VARARGS, "Base game pack availability"},
    {"is_displayable", py_true, METH_VARARGS, "Stub"},
    {"is_entitled_pack", py_zone_pack_available, METH_VARARGS, "Base game entitlement"},
    {"is_event_enabled", py_false, METH_VARARGS, "Stub"},
    {"is_granted_or_non_account_reward_item", py_false, METH_VARARGS, "Stub"},
    {"is_installed_pack", py_zone_pack_available, METH_VARARGS, "Base game installed check"},
    {"remove_sim", py_none, METH_VARARGS, "Stub"},
    {"set_initial_unit_rent_prices", py_none, METH_VARARGS, "Stub"},
    {"show_mtx_lock_icon", py_false, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_zone_mod = {PyModuleDef_HEAD_INIT, "_zone", "OpenTS4 shim", -1, g_zone_methods, nullptr, nullptr, nullptr, nullptr};
PyMODINIT_FUNC PyInit__zone(void) {
    PyObject* mod = PyModule_Create(&g_zone_mod);
    if (!mod) return nullptr;
    if (PyObject* cls = make_stub_class("Zone")) PyModule_AddObject(mod, "Zone", cls);
    return mod;
}

} // namespace

bool register_sim_stub_shims() {
    return PyImport_AppendInittab("_collection_utils", &PyInit__collection_utils) != -1 &&
           PyImport_AppendInittab("_guid", &PyInit__guid) != -1 &&
           PyImport_AppendInittab("_sim_irq", &PyInit__sim_irq) != -1 &&
           PyImport_AppendInittab("_social_module", &PyInit__social_module) != -1 &&
           PyImport_AppendInittab("_action_primitive", &PyInit__action_primitive) != -1 &&
           PyImport_AppendInittab("_primitive", &PyInit__primitive) != -1 &&
           PyImport_AppendInittab("_tuning", &PyInit__tuning) != -1 &&
           PyImport_AppendInittab("_footprints", &PyInit__footprints) != -1 &&
           PyImport_AppendInittab("_line_of_sight", &PyInit__line_of_sight) != -1 &&
           PyImport_AppendInittab("_kingdom", &PyInit__kingdom) != -1 &&
           PyImport_AppendInittab("_areaops", &PyInit__areaops) != -1 &&
           PyImport_AppendInittab("_zone", &PyInit__zone) != -1;
}

} // namespace opents4::runtime::py_shims

#endif
