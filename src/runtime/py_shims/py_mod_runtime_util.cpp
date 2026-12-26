// src/runtime/py_shims/py_mod_runtime_util.cpp
//
// Clean-room shims for lightweight runtime/world native modules required during
// Maxis Python boot: _pythonutils, _filemonitor, _perf_api, _profiler,
// _profanity_filter, _mdz, _debugvis, _persistence_module, _lot, _terrain.

#include "runtime/py_shims/py_shims.hpp"

#ifdef OPENTS4_ENABLE_PYTHON37

#define PY_SSIZE_T_CLEAN
#include <Python.h>

namespace opents4::runtime::py_shims {

namespace {

PyObject* py_ret_none(PyObject*, PyObject*) { Py_RETURN_NONE; }
PyObject* py_ret_false(PyObject*, PyObject*) { Py_RETURN_FALSE; }
PyObject* py_ret_zero(PyObject*, PyObject*) { return PyLong_FromLong(0); }
PyObject* py_ret_zero_float(PyObject*, PyObject*) { return PyFloat_FromDouble(0.0); }
PyObject* py_ret_empty_str(PyObject*, PyObject*) { return PyUnicode_FromString(""); }
PyObject* py_ret_empty_tuple(PyObject*, PyObject*) { return PyTuple_New(0); }

// --- _pythonutils ---
PyMethodDef g_pyutils_methods[] = {
    {"change_gc_policy", py_ret_none, METH_VARARGS, "Stub"},
    {"set_function_closure", py_ret_none, METH_VARARGS, "Stub"},
    {"try_highwater_gc", py_ret_false, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_pyutils_mod = {
    PyModuleDef_HEAD_INIT, "_pythonutils", "OpenTS4 _pythonutils shim", -1,
    g_pyutils_methods, nullptr, nullptr, nullptr, nullptr,
};
PyMODINIT_FUNC PyInit__pythonutils(void) {
    PyObject* mod = PyModule_Create(&g_pyutils_mod);
    if (!mod) return nullptr;
    PyRun_SimpleString(
        "class _O4TupleDescriptor:\n"
        "    def __init__(self, index=0, *a, **k): self.index = index\n"
        "    def __get__(self, obj, objtype=None): return self if obj is None else obj[self.index]\n"
        "    def __call__(self, obj): return obj[self.index]\n"
        "    def __float__(self): return 0.0\n"
    );
    PyObject* m = PyImport_AddModule("__main__");
    if (m) {
        PyObject* cls = PyObject_GetAttrString(m, "_O4TupleDescriptor");
        if (cls) PyModule_AddObject(mod, "tupledescriptor", cls);
    }
    return mod;
}

// --- _filemonitor ---
PyModuleDef g_filemonitor_mod = {
    PyModuleDef_HEAD_INIT, "_filemonitor", "OpenTS4 _filemonitor shim", -1,
    nullptr, nullptr, nullptr, nullptr, nullptr,
};
PyMODINIT_FUNC PyInit__filemonitor(void) {
    PyObject* mod = PyModule_Create(&g_filemonitor_mod);
    if (!mod) return nullptr;
    PyModule_AddIntConstant(mod, "FILTER_FILENAME", 1);
    PyModule_AddIntConstant(mod, "FILTER_DIRNAME", 2);
    PyModule_AddIntConstant(mod, "FILTER_ATTRIBS", 4);
    PyModule_AddIntConstant(mod, "FILTER_SIZE", 8);
    PyModule_AddIntConstant(mod, "FILTER_WRITES", 16);
    PyModule_AddIntConstant(mod, "FILTER_READS", 32);
    PyModule_AddIntConstant(mod, "FILTER_CREATION", 64);
    PyModule_AddIntConstant(mod, "FILTER_SECURITY", 128);
    PyModule_AddIntConstant(mod, "ACTION_ADDED", 256);
    PyModule_AddIntConstant(mod, "ACTION_REMOVED", 512);
    PyModule_AddIntConstant(mod, "ACTION_MODIFIED", 1024);
    PyModule_AddIntConstant(mod, "ACTION_RENAMED_OLD", 2048);
    PyModule_AddIntConstant(mod, "ACTION_RENAMED_NEW", 4096);
    PyRun_SimpleString("class _O4DirMon:\n    def __init__(self, *a, **k): pass\n");
    PyObject* m = PyImport_AddModule("__main__");
    if (m) {
        PyObject* cls = PyObject_GetAttrString(m, "_O4DirMon");
        if (cls) PyModule_AddObject(mod, "DirectoryMonitor", cls);
    }
    return mod;
}

// --- _perf_api ---
PyMethodDef g_perf_methods[] = {
    {"add_counter", py_ret_none, METH_VARARGS, "Stub"},
    {"rename", py_ret_none, METH_VARARGS, "Stub"},
    {"set_counter", py_ret_none, METH_VARARGS, "Stub"},
    {"subtract_counter", py_ret_none, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_perf_mod = {
    PyModuleDef_HEAD_INIT, "_perf_api", "OpenTS4 _perf_api shim", -1,
    g_perf_methods, nullptr, nullptr, nullptr, nullptr,
};
PyMODINIT_FUNC PyInit__perf_api(void) { return PyModule_Create(&g_perf_mod); }

// --- _profiler ---
PyMethodDef g_prof_methods[] = {
    {"begin", py_ret_none, METH_VARARGS, "Stub"},
    {"begin_scope", py_ret_none, METH_VARARGS, "Stub"},
    {"end", py_ret_none, METH_VARARGS, "Stub"},
    {"end_scope", py_ret_none, METH_VARARGS, "Stub"},
    {"flush", py_ret_none, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_prof_mod = {
    PyModuleDef_HEAD_INIT, "_profiler", "OpenTS4 _profiler shim", -1,
    g_prof_methods, nullptr, nullptr, nullptr, nullptr,
};
PyMODINIT_FUNC PyInit__profiler(void) { return PyModule_Create(&g_prof_mod); }

// --- _profanity_filter ---
PyMethodDef g_profanity_methods[] = {
    {"check", py_ret_empty_str, METH_VARARGS, "Stub"},
    {"scan", py_ret_empty_tuple, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_profanity_mod = {
    PyModuleDef_HEAD_INIT, "_profanity_filter", "OpenTS4 _profanity_filter shim", -1,
    g_profanity_methods, nullptr, nullptr, nullptr, nullptr,
};
PyMODINIT_FUNC PyInit__profanity_filter(void) { return PyModule_Create(&g_profanity_mod); }

// --- _mdz ---
PyMethodDef g_mdz_methods[] = {
    {"get_zone_by_session_id", py_ret_none, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_mdz_mod = {
    PyModuleDef_HEAD_INIT, "_mdz", "OpenTS4 _mdz shim", -1,
    g_mdz_methods, nullptr, nullptr, nullptr, nullptr,
};
PyMODINIT_FUNC PyInit__mdz(void) { return PyModule_Create(&g_mdz_mod); }

// --- _debugvis ---
PyMethodDef g_debugvis_methods[] = {
    {"get_layer", py_ret_none, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_debugvis_mod = {
    PyModuleDef_HEAD_INIT, "_debugvis", "OpenTS4 _debugvis shim", -1,
    g_debugvis_methods, nullptr, nullptr, nullptr, nullptr,
};
PyMODINIT_FUNC PyInit__debugvis(void) {
    PyObject* mod = PyModule_Create(&g_debugvis_mod);
    if (!mod) return nullptr;
    PyRun_SimpleString("class _O4VisLayer:\n    def __init__(self, *a, **k): pass\n");
    PyObject* m = PyImport_AddModule("__main__");
    if (m) {
        PyObject* cls = PyObject_GetAttrString(m, "_O4VisLayer");
        if (cls) PyModule_AddObject(mod, "Layer", cls);
    }
    return mod;
}

// --- _persistence_module ---
PyMethodDef g_persist_mod_methods[] = {
    {"run_persistence_operation", py_ret_none, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_persist_mod = {
    PyModuleDef_HEAD_INIT, "_persistence_module", "OpenTS4 _persistence_module shim", -1,
    g_persist_mod_methods, nullptr, nullptr, nullptr, nullptr,
};
PyMODINIT_FUNC PyInit__persistence_module(void) { return PyModule_Create(&g_persist_mod); }

// --- _lot ---
PyMethodDef g_lot_methods[] = {
    {"get_lot_id_from_instance_id", py_ret_zero, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_lot_mod = {
    PyModuleDef_HEAD_INIT, "_lot", "OpenTS4 _lot shim", -1,
    g_lot_methods, nullptr, nullptr, nullptr, nullptr,
};
PyMODINIT_FUNC PyInit__lot(void) {
    PyObject* mod = PyModule_Create(&g_lot_mod);
    if (!mod) return nullptr;
    PyRun_SimpleString(
        "import _math as _o4_m\n"
        "class _O4Lot:\n"
        "    min_level = 0\n"
        "    max_level = 3\n"
        "    lot_id = 0\n"
        "    zone_id = 0\n"
        "    owner_household_id = 0\n"
        "    zone_owner_household_id = 0\n"
        "    creator_id = 0\n"
        "    creator_name = ''\n"
        "    name = ''\n"
        "    description = ''\n"
        "    front_side = 0\n"
        "    size_x = 20.0\n"
        "    size_z = 20.0\n"
        "    corners = (_o4_m.Vector3(0.0, 0.0, 0.0), _o4_m.Vector3(20.0, 0.0, 0.0), _o4_m.Vector3(20.0, 0.0, 20.0), _o4_m.Vector3(0.0, 0.0, 20.0))\n"
        "    furnished_lot_value = 0\n"
        "    unfurnished_lot_value = 0\n"
        "    position = _o4_m.Vector3(10.0, 0.0, 10.0)\n"
        "    orientation = _o4_m.Quaternion.IDENTITY()\n"
        "    size = _o4_m.Vector3(20.0, 0.0, 20.0)\n"
        "    center = _o4_m.Vector3(10.0, 0.0, 10.0)\n"
        "    lot_levels = {}\n"
        "    def __init__(self, *a, **k): pass\n"
        "    def is_position_on_lot(self, pos, *a, **k): return True\n"
        "    def convert_to_lot_coordinates(self, pos, *a, **k): return pos\n"
        "    def convert_from_lot_coordinates(self, pos, *a, **k): return pos\n"
        "    def set_front_side(self, side): self.front_side = side\n"
        "    def get_front_side(self): return self.front_side\n"
        "    def get_lot_level_height(self, level): return float(level) * 3.0\n"
        "    def get_object_count_by_tags(self, *a, **k): return {}\n"
        "    def get_objects_by_tags(self, *a, **k): return ()\n"
    );
    PyObject* m = PyImport_AddModule("__main__");
    if (m) {
        PyObject* cls = PyObject_GetAttrString(m, "_O4Lot");
        if (cls) PyModule_AddObject(mod, "Lot", cls);
    }
    return mod;
}

// --- _terrain ---
PyMethodDef g_terrain_methods[] = {
    {"adjust_locations_for_coastline", py_ret_none, METH_VARARGS, "Stub"},
    {"adjust_locations_for_target_water_depth", py_ret_none, METH_VARARGS, "Stub"},
    {"get_bounds", py_ret_none, METH_VARARGS, "Stub"},
    {"get_center", py_ret_none, METH_VARARGS, "Stub"},
    {"get_lot_level_height", py_ret_zero_float, METH_VARARGS, "Stub"},
    {"get_lot_level_height_and_surface_object", py_ret_none, METH_VARARGS, "Stub"},
    {"get_size", py_ret_none, METH_VARARGS, "Stub"},
    {"get_snowmask_value", py_ret_zero_float, METH_VARARGS, "Stub"},
    {"get_water_depth", py_ret_zero_float, METH_VARARGS, "Stub"},
    {"is_position_in_bounds", py_ret_false, METH_VARARGS, "Stub"},
    {"is_position_in_markup_region", py_ret_false, METH_VARARGS, "Stub"},
    {"is_terrain_tag_at_position", py_ret_false, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_terrain_mod = {
    PyModuleDef_HEAD_INIT, "_terrain", "OpenTS4 _terrain shim", -1,
    g_terrain_methods, nullptr, nullptr, nullptr, nullptr,
};
PyMODINIT_FUNC PyInit__terrain(void) { return PyModule_Create(&g_terrain_mod); }

// --- _weakrefutils ---
PyMethodDef g_weakrefutils_methods[] = {
    {"clear_weak_refs", py_ret_none, METH_VARARGS, "Clear weak references stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_weakrefutils_mod = {
    PyModuleDef_HEAD_INIT, "_weakrefutils", "OpenTS4 _weakrefutils shim", -1,
    g_weakrefutils_methods, nullptr, nullptr, nullptr, nullptr,
};
PyMODINIT_FUNC PyInit__weakrefutils(void) { return PyModule_Create(&g_weakrefutils_mod); }

// --- _net_proto2___python ---
PyMethodDef g_net_proto2_methods[] = {
    {"BuildFile", py_ret_none, METH_VARARGS, "Stub"},
    {"NewCDescriptorPool", py_ret_none, METH_VARARGS, "Stub"},
    {"NewCMessage", py_ret_none, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};
PyModuleDef g_net_proto2_mod = {
    PyModuleDef_HEAD_INIT, "_net_proto2___python", "OpenTS4 _net_proto2___python shim", -1,
    g_net_proto2_methods, nullptr, nullptr, nullptr, nullptr,
};
PyMODINIT_FUNC PyInit__net_proto2___python(void) {
    PyObject* mod = PyModule_Create(&g_net_proto2_mod);
    if (!mod) return nullptr;
    PyModule_AddIntConstant(mod, "CPPTYPE_MESSAGE", 10);
    PyModule_AddIntConstant(mod, "LABEL_OPTIONAL", 1);
    PyModule_AddIntConstant(mod, "LABEL_REPEATED", 3);
    PyModule_AddIntConstant(mod, "LABEL_REQUIRED", 2);
    PyModule_AddIntConstant(mod, "TYPE_MESSAGE", 11);
    return mod;
}

} // namespace

bool register_runtime_util_shims() {
    return PyImport_AppendInittab("_pythonutils", &PyInit__pythonutils) != -1 &&
           PyImport_AppendInittab("_filemonitor", &PyInit__filemonitor) != -1 &&
           PyImport_AppendInittab("_perf_api", &PyInit__perf_api) != -1 &&
           PyImport_AppendInittab("_profiler", &PyInit__profiler) != -1 &&
           PyImport_AppendInittab("_profanity_filter", &PyInit__profanity_filter) != -1 &&
           PyImport_AppendInittab("_mdz", &PyInit__mdz) != -1 &&
           PyImport_AppendInittab("_debugvis", &PyInit__debugvis) != -1 &&
           PyImport_AppendInittab("_persistence_module", &PyInit__persistence_module) != -1 &&
           PyImport_AppendInittab("_lot", &PyInit__lot) != -1 &&
           PyImport_AppendInittab("_terrain", &PyInit__terrain) != -1 &&
           PyImport_AppendInittab("_weakrefutils", &PyInit__weakrefutils) != -1 &&
           PyImport_AppendInittab("_net_proto2___python", &PyInit__net_proto2___python) != -1;
}

} // namespace opents4::runtime::py_shims

#endif
