// src/runtime/py_shims/py_mod_core.cpp
//
// Clean-room native C-extension shims for core runtime modules:
//   _hashutil, _omega, _telemetry, _sims4_collections, _trace,
//   _commands, and _persistence_primitives.

#include "runtime/py_shims/py_shims.hpp"

#ifdef OPENTS4_ENABLE_PYTHON37

#include "core/hash.hpp"
#include "core/trace.hpp"

#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include <string>
#include <vector>

namespace opents4::runtime::py_shims {

namespace {

EngineHost* g_host = nullptr;

// --- _hashutil ---
PyObject* py_hashutil_hash32(PyObject*, PyObject* args) {
    const char* text = nullptr;
    if (!PyArg_ParseTuple(args, "s", &text)) return nullptr;
    return PyLong_FromUnsignedLong(core::fnv32(text));
}

PyObject* py_hashutil_hash64(PyObject*, PyObject* args) {
    const char* text = nullptr;
    if (!PyArg_ParseTuple(args, "s", &text)) return nullptr;
    return PyLong_FromUnsignedLongLong(core::fnv64(text));
}

PyObject* py_hashutil_unhash64(PyObject*, PyObject*) {
    Py_RETURN_NONE;
}

PyMethodDef g_hashutil_methods[] = {
    {"hash32", py_hashutil_hash32, METH_VARARGS, "Compute EA FNV-1 32-bit hash"},
    {"hash64", py_hashutil_hash64, METH_VARARGS, "Compute EA FNV-1 64-bit hash"},
    {"unhash64", py_hashutil_unhash64, METH_VARARGS, "Reverse lookup stub"},
    {nullptr, nullptr, 0, nullptr},
};

PyModuleDef g_hashutil_module = {
    PyModuleDef_HEAD_INIT, "_hashutil", "OpenTS4 _hashutil shim", -1,
    g_hashutil_methods, nullptr, nullptr, nullptr, nullptr,
};

PyMODINIT_FUNC PyInit__hashutil(void) {
    PyObject* mod = PyModule_Create(&g_hashutil_module);
    if (!mod) return nullptr;
    PyModule_AddIntConstant(mod, "KEYNAMEMAPTYPE_UNUSED", 0);
    PyModule_AddIntConstant(mod, "KEYNAMEMAPTYPE_RESOURCESTRINGS", 1);
    PyModule_AddIntConstant(mod, "KEYNAMEMAPTYPE_STRINGHASHES", 2);
    PyModule_AddIntConstant(mod, "KEYNAMEMAPTYPE_RESOURCES", 3);
    PyModule_AddIntConstant(mod, "KEYNAMEMAPTYPE_OBJECTINSTANCES", 4);
    PyModule_AddIntConstant(mod, "KEYNAMEMAPTYPE_TUNINGINSTANCES", 5);
    PyModule_AddIntConstant(mod, "KEYNAMEMAPTYPE_SWARM", 6);
    PyModule_AddIntConstant(mod, "KEYNAMEMAPTYPE_END", 7);
    return mod;
}

// --- _omega ---
PyObject* py_omega_send(PyObject*, PyObject* args) {
    unsigned long long session_id = 0;
    unsigned int msg_id = 0;
    const char* buf = nullptr;
    Py_ssize_t len = 0;
    if (!PyArg_ParseTuple(args, "KIy#", &session_id, &msg_id, &buf, &len)) {
        return nullptr;
    }
    if (g_host) {
        std::vector<uint8_t> payload(
            reinterpret_cast<const uint8_t*>(buf),
            reinterpret_cast<const uint8_t*>(buf) + len
        );
        g_host->omega().send(session_id, msg_id, std::move(payload));
    }
    Py_RETURN_TRUE;
}

PyMethodDef g_omega_methods[] = {
    {"send", py_omega_send, METH_VARARGS, "Send serialized message via OmegaBus"},
    {nullptr, nullptr, 0, nullptr},
};

PyModuleDef g_omega_module = {
    PyModuleDef_HEAD_INIT, "_omega", "OpenTS4 _omega shim", -1,
    g_omega_methods, nullptr, nullptr, nullptr, nullptr,
};

PyMODINIT_FUNC PyInit__omega(void) {
    return PyModule_Create(&g_omega_module);
}

// --- _telemetry ---
PyObject* py_noop_none(PyObject*, PyObject*) {
    Py_RETURN_NONE;
}

PyObject* py_noop_false(PyObject*, PyObject*) {
    Py_RETURN_FALSE;
}

PyObject* py_noop_true(PyObject*, PyObject*) {
    Py_RETURN_TRUE;
}

PyMethodDef g_telemetry_methods[] = {
    {"log_event", py_noop_none, METH_VARARGS, "No-op telemetry sink"},
    {nullptr, nullptr, 0, nullptr},
};

PyModuleDef g_telemetry_module = {
    PyModuleDef_HEAD_INIT, "_telemetry", "OpenTS4 _telemetry shim", -1,
    g_telemetry_methods, nullptr, nullptr, nullptr, nullptr,
};

PyMODINIT_FUNC PyInit__telemetry(void) {
    return PyModule_Create(&g_telemetry_module);
}

// --- _sims4_collections ---
PyObject* py_dict_intersection_match(PyObject*, PyObject* args) {
    PyObject* a = nullptr;
    PyObject* b = nullptr;
    if (!PyArg_ParseTuple(args, "OO", &a, &b)) return nullptr;
    if (!PyDict_Check(a) || !PyDict_Check(b)) Py_RETURN_FALSE;
    PyObject* key = nullptr;
    PyObject* val_a = nullptr;
    Py_ssize_t pos = 0;
    while (PyDict_Next(a, &pos, &key, &val_a)) {
        PyObject* val_b = PyDict_GetItem(b, key);
        if (val_b != nullptr) {
            const int eq = PyObject_RichCompareBool(val_a, val_b, Py_EQ);
            if (eq < 0) return nullptr;
            if (eq == 0) Py_RETURN_FALSE;
        }
    }
    Py_RETURN_TRUE;
}

PyMethodDef g_sims4_collections_methods[] = {
    {"dictionary_intersection_values_match", py_dict_intersection_match, METH_VARARGS,
     "Return True if shared keys between two dicts have equal values"},
    {nullptr, nullptr, 0, nullptr},
};

PyModuleDef g_sims4_collections_module = {
    PyModuleDef_HEAD_INIT, "_sims4_collections", "OpenTS4 _sims4_collections shim", -1,
    g_sims4_collections_methods, nullptr, nullptr, nullptr, nullptr,
};

PyMODINIT_FUNC PyInit__sims4_collections(void) {
    PyObject* mod = PyModule_Create(&g_sims4_collections_module);
    if (!mod) return nullptr;
    PyRun_SimpleString(
        "class _OpenTS4FrozenDict(dict):\n"
        "    def __hash__(self): return hash(frozenset(self.items()))\n"
        "    def _ro(self, *a, **k): raise TypeError('frozendict is immutable')\n"
        "    __setitem__ = __delitem__ = clear = pop = popitem = setdefault = update = _ro\n"
    );
    PyObject* main_mod = PyImport_AddModule("__main__");
    PyObject* fd_cls = main_mod ? PyObject_GetAttrString(main_mod, "_OpenTS4FrozenDict") : nullptr;
    if (fd_cls) {
        PyModule_AddObject(mod, "frozendict", fd_cls);
    }
    return mod;
}

// --- _trace ---
PyObject* py_trace_emit(PyObject*, PyObject* args) {
    int type = 0;
    int level = 0;
    const char* group = "";
    const char* msg = "";
    if (PyArg_ParseTuple(args, "iiss", &type, &level, &group, &msg)) {
        (void)type;
        (void)level;
        core::log_info(group, msg);
    } else {
        PyErr_Clear();
    }
    Py_RETURN_NONE;
}

PyObject* py_trace_emit_kw(PyObject*, PyObject* args, PyObject* kwargs) {
    (void)kwargs;
    return py_trace_emit(nullptr, args);
}

PyObject* py_trace_should_trace(PyObject*, PyObject* args) {
    int type = 0;
    const char* group = nullptr;
    int level = 0;
    if (PyArg_ParseTuple(args, "isi", &type, &group, &level)) {
        (void)type;
        (void)group;
        if (level >= 150) {
            Py_RETURN_TRUE;
        }
    } else {
        PyErr_Clear();
    }
    Py_RETURN_FALSE;
}

PyMethodDef g_trace_methods[] = {
    {"config", py_noop_none, METH_VARARGS, "Configure trace channel"},
    {"log_exception", py_noop_none, METH_VARARGS, "Log exception"},
    {"prod_trace", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_trace_emit_kw)), METH_VARARGS | METH_KEYWORDS, "Emit production trace"},
    {"reset", py_noop_none, METH_VARARGS, "Reset trace state"},
    {"set_color", py_noop_none, METH_VARARGS, "Set trace color"},
    {"set_level", py_noop_none, METH_VARARGS, "Set trace level"},
    {"should_trace", py_trace_should_trace, METH_VARARGS, "Query if channel traces"},
    {"show_sim_error", py_noop_none, METH_VARARGS, "Show sim error"},
    {"trace", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_trace_emit_kw)), METH_VARARGS | METH_KEYWORDS, "Emit trace message"},
    {nullptr, nullptr, 0, nullptr},
};

PyModuleDef g_trace_module = {
    PyModuleDef_HEAD_INIT, "_trace", "OpenTS4 _trace shim", -1,
    g_trace_methods, nullptr, nullptr, nullptr, nullptr,
};

PyMODINIT_FUNC PyInit__trace(void) {
    PyObject* mod = PyModule_Create(&g_trace_module);
    if (!mod) return nullptr;
    PyModule_AddIntConstant(mod, "LEVEL_UNDEFINED", 0);
    PyModule_AddIntConstant(mod, "LEVEL_DEBUG", 25);
    PyModule_AddIntConstant(mod, "LEVEL_INFO", 50);
    PyModule_AddIntConstant(mod, "LEVEL_WARN", 100);
    PyModule_AddIntConstant(mod, "LEVEL_ERROR", 150);
    PyModule_AddIntConstant(mod, "LEVEL_FATAL", 200);
    PyModule_AddIntConstant(mod, "RESULT_NONE", 0);
    PyModule_AddIntConstant(mod, "RESULT_BREAK", 1);
    PyModule_AddIntConstant(mod, "RESULT_DISABLE", 2);
    PyModule_AddIntConstant(mod, "TYPE_ASSERT", 0);
    PyModule_AddIntConstant(mod, "TYPE_VERIFY", 1);
    PyModule_AddIntConstant(mod, "TYPE_TRACE", 2);
    PyModule_AddIntConstant(mod, "TYPE_FAIL", 3);
    PyModule_AddIntConstant(mod, "TYPE_LOG", 4);
    return mod;
}

// --- _commands ---
PyObject* py_commands_register(PyObject*, PyObject* args) {
    (void)args;
    Py_RETURN_NONE;
}

PyObject* py_commands_output(PyObject*, PyObject* args) {
    const char* text = nullptr;
    if (PyArg_ParseTuple(args, "s", &text) || PyArg_ParseTuple(args, "sO", &text, &args)) {
        core::log_info("cmd", text);
    } else {
        PyErr_Clear();
    }
    Py_RETURN_NONE;
}

PyMethodDef g_commands_methods[] = {
    {"automation_output", py_commands_output, METH_VARARGS, "Automation output"},
    {"client_cheat", py_noop_false, METH_VARARGS, "Client cheat stub"},
    {"describe", py_noop_none, METH_VARARGS, "Describe command"},
    {"execute", py_noop_true, METH_VARARGS, "Execute command"},
    {"output", py_commands_output, METH_VARARGS, "Command output"},
    {"register", py_commands_register, METH_VARARGS, "Register command"},
    {"unregister", py_noop_none, METH_VARARGS, "Unregister command"},
    {nullptr, nullptr, 0, nullptr},
};

PyModuleDef g_commands_module = {
    PyModuleDef_HEAD_INIT, "_commands", "OpenTS4 _commands shim", -1,
    g_commands_methods, nullptr, nullptr, nullptr, nullptr,
};

PyMODINIT_FUNC PyInit__commands(void) {
    return PyModule_Create(&g_commands_module);
}

// --- _persistence_primitives ---
PyObject* py_persistence_factory(PyObject*, PyObject*) {
    Py_RETURN_NONE;
}

PyMethodDef g_persistence_primitives_methods[] = {
    {"factory", py_persistence_factory, METH_VARARGS, "Persistence factory stub"},
    {nullptr, nullptr, 0, nullptr},
};

PyModuleDef g_persistence_primitives_module = {
    PyModuleDef_HEAD_INIT, "_persistence_primitives", "OpenTS4 _persistence_primitives shim", -1,
    g_persistence_primitives_methods, nullptr, nullptr, nullptr, nullptr,
};

PyMODINIT_FUNC PyInit__persistence_primitives(void) {
    PyObject* mod = PyModule_Create(&g_persistence_primitives_module);
    if (!mod) return nullptr;
    PyModule_AddIntConstant(mod, "DONE", 0);
    PyModule_AddIntConstant(mod, "DATA", 1);
    PyModule_AddIntConstant(mod, "PersistVersion", 5);
    return mod;
}

} // namespace

void set_active_host(EngineHost* host) noexcept {
    g_host = host;
}

EngineHost* get_active_host() noexcept {
    return g_host;
}

bool register_core_shims() {
    return PyImport_AppendInittab("_hashutil", &PyInit__hashutil) != -1 &&
           PyImport_AppendInittab("_omega", &PyInit__omega) != -1 &&
           PyImport_AppendInittab("_telemetry", &PyInit__telemetry) != -1 &&
           PyImport_AppendInittab("_sims4_collections", &PyInit__sims4_collections) != -1 &&
           PyImport_AppendInittab("_trace", &PyInit__trace) != -1 &&
           PyImport_AppendInittab("_commands", &PyInit__commands) != -1 &&
           PyImport_AppendInittab("_persistence_primitives", &PyInit__persistence_primitives) != -1;
}

} // namespace opents4::runtime::py_shims

#endif
