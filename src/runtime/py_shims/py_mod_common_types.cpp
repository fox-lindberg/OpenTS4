// src/runtime/py_shims/py_mod_common_types.cpp
//
// Clean-room _common_types shim exposing pack identifier integer constants.
// Avoids embedding proprietary pack catalogs; starts with BASE_GAME = 0 and
// standard EP/GP/SP/FP slots so sims4.common and services can initialize.

#include "runtime/py_shims/py_shims.hpp"

#ifdef OPENTS4_ENABLE_PYTHON37

#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include <cstdio>

namespace opents4::runtime::py_shims {

namespace {

PyModuleDef g_common_types_module = {
    PyModuleDef_HEAD_INIT, "_common_types", "OpenTS4 _common_types shim", -1,
    nullptr, nullptr, nullptr, nullptr, nullptr,
};

PyMODINIT_FUNC PyInit__common_types(void) {
    PyObject* mod = PyModule_Create(&g_common_types_module);
    if (!mod) return nullptr;

    PyModule_AddIntConstant(mod, "BASE_GAME", 0);
    // Register minimal placeholder pack IDs for enum reflection compatibility.
    for (int i = 1; i <= 25; ++i) {
        char name[16];
        std::snprintf(name, sizeof(name), "EP%02d", i);
        PyModule_AddIntConstant(mod, name, i);
    }
    for (int i = 1; i <= 25; ++i) {
        char name[16];
        std::snprintf(name, sizeof(name), "GP%02d", i);
        PyModule_AddIntConstant(mod, name, 100 + i);
    }
    for (int i = 1; i <= 99; ++i) {
        char name[16];
        std::snprintf(name, sizeof(name), "SP%02d", i);
        PyModule_AddIntConstant(mod, name, 200 + i);
    }
    PyModule_AddIntConstant(mod, "FP01", 301);
    return mod;
}

} // namespace

bool register_common_types_shim() {
    return PyImport_AppendInittab("_common_types", &PyInit__common_types) != -1;
}

} // namespace opents4::runtime::py_shims

#endif
