// src/runtime/py_shims/py_mod_animation.cpp
//
// Clean-room _animation C-extension shim exposing ArbBase, AsmBase, track and
// censor constants, and minimal native helper stubs required by uid and services.

#include "runtime/py_shims/py_shims.hpp"

#ifdef OPENTS4_ENABLE_PYTHON37

#define PY_SSIZE_T_CLEAN
#include <Python.h>

namespace opents4::runtime::py_shims {

namespace {

PyObject* py_anim_noop_none(PyObject*, PyObject*) {
    Py_RETURN_NONE;
}

PyObject* py_anim_zero(PyObject*, PyObject*) {
    return PyLong_FromLong(0);
}

PyMethodDef g_anim_methods[] = {
    {"enable_native_reaction_event_handling", py_anim_noop_none, METH_VARARGS, "Stub"},
    {"get_initial_offset_for_clip", py_anim_noop_none, METH_VARARGS, "Stub"},
    {"get_joint_name_for_hash_from_rig", py_anim_noop_none, METH_VARARGS, "Stub"},
    {"get_joint_name_for_index_from_rig", py_anim_noop_none, METH_VARARGS, "Stub"},
    {"get_joint_transform_from_rig", py_anim_noop_none, METH_VARARGS, "Stub"},
    {"get_mirrored_joint_name_hash", py_anim_zero, METH_VARARGS, "Stub"},
    {"update_post_condition_arb", py_anim_noop_none, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};

PyModuleDef g_anim_module = {
    PyModuleDef_HEAD_INIT, "_animation", "OpenTS4 _animation shim", -1,
    g_anim_methods, nullptr, nullptr, nullptr, nullptr,
};

PyMODINIT_FUNC PyInit__animation(void) {
    PyObject* mod = PyModule_Create(&g_anim_module);
    if (!mod) return nullptr;

    PyModule_AddIntConstant(mod, "CENSOREVENT_STATE_OFF", 0);
    PyModule_AddIntConstant(mod, "CENSOREVENT_STATE_TORSO", 1);
    PyModule_AddIntConstant(mod, "CENSOREVENT_STATE_TORSOPELVIS", 2);
    PyModule_AddIntConstant(mod, "CENSOREVENT_STATE_PELVIS", 3);
    PyModule_AddIntConstant(mod, "CENSOREVENT_STATE_FULLBODY", 4);
    PyModule_AddIntConstant(mod, "CENSOREVENT_STATE_RHAND", 5);
    PyModule_AddIntConstant(mod, "CENSOREVENT_STATE_LHAND", 6);
    PyModule_AddIntConstant(mod, "CENSOREVENT_STATE_TODDLERPELVIS", 7);
    PyModule_AddIntConstant(mod, "CENSOREVENT_STATE_FACE", 8);
    PyModule_AddIntConstant(mod, "EVENT_TIME_FROM_START", 0);
    PyModule_AddIntConstant(mod, "EVENT_TIME_FROM_END", 1);
    PyModule_AddIntConstant(mod, "TRACK_IDLE", 1000);
    PyModule_AddIntConstant(mod, "TRACK_LOW", 6000);
    PyModule_AddIntConstant(mod, "TRACK_WING_IDLE", 6500);
    PyModule_AddIntConstant(mod, "TRACK_LOWPLUS", 8000);
    PyModule_AddIntConstant(mod, "TRACK_NORMAL", 10000);
    PyModule_AddIntConstant(mod, "TRACK_NORMALPLUS", 15000);
    PyModule_AddIntConstant(mod, "TRACK_LOCOMOTION_OVERLAY", 17500);
    PyModule_AddIntConstant(mod, "TRACK_HIGH", 20000);
    PyModule_AddIntConstant(mod, "TRACK_HIGHPLUS", 25000);
    PyModule_AddIntConstant(mod, "TRACK_CARRYRIGHT", 30000);
    PyModule_AddIntConstant(mod, "TRACK_CARRYRIGHTPLUS", 35000);
    PyModule_AddIntConstant(mod, "TRACK_CARRYLEFT", 40000);
    PyModule_AddIntConstant(mod, "TRACK_CARRYLEFTPLUS", 45000);
    PyModule_AddIntConstant(mod, "TRACK_CARRYBACK", 47000);
    PyModule_AddIntConstant(mod, "TRACK_CARRYINTERACTION", 50000);
    PyModule_AddIntConstant(mod, "TRACK_CARRYOVERRIDE", 60000);
    PyModule_AddIntConstant(mod, "TRACK_ULTRA", 70000);
    PyModule_AddIntConstant(mod, "TRACK_ULTRAPLUS", 75000);
    PyModule_AddIntConstant(mod, "TRACK_WING_OVERLAY", 85000);
    PyModule_AddIntConstant(mod, "_ASM_ACTORTYPE_INVALID", -1);
    PyModule_AddIntConstant(mod, "_ASM_ACTORTYPE_SIM", 0);
    PyModule_AddIntConstant(mod, "_ASM_ACTORTYPE_OBJECT", 1);
    PyModule_AddIntConstant(mod, "_ASM_ACTORTYPE_PROP", 2);
    PyModule_AddIntConstant(mod, "_ASM_REQUESTRESULT_TARGET_STATE_NOT_FOUND", 0);
    PyModule_AddIntConstant(mod, "_ASM_REQUESTRESULT_TARGET_JUMPED_TO_TARGET_STATE", 1);
    PyModule_AddIntConstant(mod, "_ASM_REQUESTRESULT_SUCCESS", 2);

    PyRun_SimpleString(
        "class _OpenTS4ArbBase:\n"
        "    def __init__(self, *a, **k): pass\n"
        "class _OpenTS4AsmBase:\n"
        "    def __init__(self, *a, **k): pass\n"
    );
    PyObject* main_mod = PyImport_AddModule("__main__");
    if (main_mod) {
        PyObject* arb = PyObject_GetAttrString(main_mod, "_OpenTS4ArbBase");
        if (arb) PyModule_AddObject(mod, "ArbBase", arb);
        PyObject* asm_cls = PyObject_GetAttrString(main_mod, "_OpenTS4AsmBase");
        if (asm_cls) PyModule_AddObject(mod, "AsmBase", asm_cls);
    }
    return mod;
}

} // namespace

bool register_animation_shim() {
    return PyImport_AppendInittab("_animation", &PyInit__animation) != -1;
}

} // namespace opents4::runtime::py_shims

#endif
