// src/runtime/py_shims/py_mod_resourceman.cpp
//
// Clean-room _resourceman C-extension shim backed by opents4::assets::ResourceManager.
// Provides the Key/Resource types, RESMAN_API_VERSION, LOT_LOAD_* constants,
// and resource lookup/list/load entrypoints expected by sims4.resources and paths.

#include "runtime/py_shims/py_shims.hpp"

#ifdef OPENTS4_ENABLE_PYTHON37

#include "core/hash.hpp"

#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include <cstdint>
#include <string>
#include <vector>

namespace opents4::runtime::py_shims {

namespace {

bool extract_tgi(PyObject* key_obj, core::TgiKey& out) {
    if (!key_obj) return false;
    PyObject* py_type = PyObject_GetAttrString(key_obj, "type");
    PyObject* py_group = PyObject_GetAttrString(key_obj, "group");
    PyObject* py_inst = PyObject_GetAttrString(key_obj, "instance");
    if (!py_type || !py_group || !py_inst) {
        Py_XDECREF(py_type);
        Py_XDECREF(py_group);
        Py_XDECREF(py_inst);
        PyErr_Clear();
        return false;
    }
    out.type = static_cast<uint32_t>(PyLong_AsUnsignedLongMask(py_type));
    out.group = static_cast<uint32_t>(PyLong_AsUnsignedLongMask(py_group));
    out.instance = static_cast<uint64_t>(PyLong_AsUnsignedLongLongMask(py_inst));
    Py_DECREF(py_type);
    Py_DECREF(py_group);
    Py_DECREF(py_inst);
    return !PyErr_Occurred();
}

PyObject* py_resman_does_key_exist(PyObject*, PyObject* args) {
    PyObject* key_obj = nullptr;
    if (!PyArg_ParseTuple(args, "O", &key_obj)) return nullptr;
    EngineHost* host = get_active_host();
    core::TgiKey tgi;
    if (host && extract_tgi(key_obj, tgi) && host->resources().find(tgi) != nullptr) {
        Py_RETURN_TRUE;
    }
    Py_RETURN_FALSE;
}

PyObject* py_resman_load(PyObject*, PyObject* args) {
    PyObject* key_obj = nullptr;
    if (!PyArg_ParseTuple(args, "O", &key_obj)) return nullptr;
    EngineHost* host = get_active_host();
    core::TgiKey tgi;
    if (!host || !extract_tgi(key_obj, tgi)) {
        Py_RETURN_NONE;
    }
    std::vector<uint8_t> payload;
    std::string err;
    if (!host->resources().read(tgi, payload, err)) {
        Py_RETURN_NONE;
    }
    return PyBytes_FromStringAndSize(
        reinterpret_cast<const char*>(payload.data()),
        static_cast<Py_ssize_t>(payload.size())
    );
}

PyObject* py_resman_identity(PyObject*, PyObject* args) {
    PyObject* obj = Py_None;
    if (!PyArg_ParseTuple(args, "|O", &obj)) return nullptr;
    Py_INCREF(obj);
    return obj;
}

PyObject* py_resman_noop_none(PyObject*, PyObject*) {
    Py_RETURN_NONE;
}

PyObject* py_resman_list_local(PyObject*, PyObject* args, PyObject* kwargs) {
    (void)args;
    (void)kwargs;
    // Returns (localwork_keys, localwork_no_packager_keys) tuple per public contract.
    return Py_BuildValue("(NN)", PyList_New(0), PyList_New(0));
}

PyObject* py_resman_list_kw(PyObject*, PyObject* args, PyObject* kwargs) {
    unsigned int type_id = 0;
    unsigned int group_id = 0;
    unsigned long long instance_id = 0;
    int include_packed = 1;
    PyObject* key_obj = nullptr;
    PyObject* filter_obj = nullptr;
    static const char* kwlist[] = {"key", "type", "group", "instance", "include_packed", "filter", nullptr};
    // Support both positional (type_id) and keyword (key=..., type=..., group=..., instance=...) forms.
    if (kwargs && PyDict_Size(kwargs) > 0) {
        if (!PyArg_ParseTupleAndKeywords(args, kwargs, "|OIIKpO", const_cast<char**>(kwlist),
                                         &key_obj, &type_id, &group_id, &instance_id,
                                         &include_packed, &filter_obj)) {
            PyErr_Clear();
            // Fallback: pull 'type' directly from kwargs dict.
            if (PyObject* py_type = PyDict_GetItemString(kwargs, "type")) {
                type_id = static_cast<unsigned int>(PyLong_AsUnsignedLongMask(py_type));
            }
            if (PyObject* py_group = PyDict_GetItemString(kwargs, "group")) {
                group_id = static_cast<unsigned int>(PyLong_AsUnsignedLongMask(py_group));
            }
            if (PyObject* py_inst = PyDict_GetItemString(kwargs, "instance")) {
                instance_id = PyLong_AsUnsignedLongLongMask(py_inst);
            }
        } else if (key_obj && key_obj != Py_None) {
            core::TgiKey tgi;
            if (extract_tgi(key_obj, tgi)) {
                type_id = tgi.type;
                group_id = tgi.group;
                instance_id = tgi.instance;
            }
        }
    } else if (!PyArg_ParseTuple(args, "|I", &type_id)) {
        PyErr_Clear();
    }
    if (type_id != 0) {
        EngineHost* host = get_active_host();
        if (host) {
            const auto keys = host->resources().keys_of_type(type_id);
            PyObject* main_mod = PyImport_AddModule("__main__");
            PyObject* key_cls = main_mod ? PyObject_GetAttrString(main_mod, "_OpenTS4ResKey") : nullptr;
            PyObject* out = PyList_New(0);
            if (!out) {
                Py_XDECREF(key_cls);
                return nullptr;
            }
            for (const auto& k : keys) {
                if (group_id != 0 && k.group != group_id) continue;
                if (instance_id != 0 && k.instance != instance_id) continue;
                PyObject* item = key_cls
                    ? PyObject_CallFunction(key_cls, "IK I", k.type,
                                            static_cast<unsigned long long>(k.instance), k.group)
                    : Py_BuildValue("(IIK)", k.type, k.group,
                                    static_cast<unsigned long long>(k.instance));
                if (!item || PyList_Append(out, item) != 0) {
                    Py_XDECREF(item);
                    Py_XDECREF(key_cls);
                    Py_DECREF(out);
                    return nullptr;
                }
                Py_DECREF(item);
            }
            Py_XDECREF(key_cls);
            return out;
        }
    }
    return PyList_New(0);
}

PyObject* py_resman_empty_list(PyObject*, PyObject*) {
    return PyList_New(0);
}

PyMethodDef g_resman_methods[] = {
    {"databases", py_resman_empty_list, METH_VARARGS, "Mounted package list"},
    {"does_key_exist", py_resman_does_key_exist, METH_VARARGS, "Check if TGI key exists"},
    {"get_name_from_key", py_resman_noop_none, METH_VARARGS, "Key reverse-lookup stub"},
    {"get_normalized_key", py_resman_identity, METH_VARARGS, "Return normalized key"},
    {"list", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_resman_list_kw)), METH_VARARGS | METH_KEYWORDS, "List resource keys by type"},
    {"list_local", reinterpret_cast<PyCFunction>(reinterpret_cast<void(*)()>(py_resman_list_local)), METH_VARARGS | METH_KEYWORDS, "List local resource keys"},
    {"load", py_resman_load, METH_VARARGS, "Load decompressed resource bytes"},
    {"make_resource_hot_swappable", py_resman_noop_none, METH_VARARGS, "Hot-swap stub"},
    {"purge_cache", py_resman_noop_none, METH_VARARGS, "Purge cache stub"},
    {"python_telemetry_event", py_resman_noop_none, METH_VARARGS, "Telemetry stub"},
    {"register_change_notification", py_resman_noop_none, METH_VARARGS, "Change hook stub"},
    {"register_pack_hotload_callback", py_resman_noop_none, METH_VARARGS, "Hotload stub"},
    {"register_pack_hotload_request_callback", py_resman_noop_none, METH_VARARGS, "Hotload req stub"},
    {"release_preload_buffers", py_resman_noop_none, METH_VARARGS, "Preload buffer stub"},
    {"unregister_change_notification", py_resman_noop_none, METH_VARARGS, "Unregister stub"},
    {nullptr, nullptr, 0, nullptr},
};

PyModuleDef g_resman_module = {
    PyModuleDef_HEAD_INIT, "_resourceman", "OpenTS4 _resourceman shim", -1,
    g_resman_methods, nullptr, nullptr, nullptr, nullptr,
};

PyMODINIT_FUNC PyInit__resourceman(void) {
    PyObject* mod = PyModule_Create(&g_resman_module);
    if (!mod) return nullptr;

    PyModule_AddIntConstant(mod, "RESMAN_API_VERSION", 2);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ZONE_SPIN_UP_BEGIN", 10000);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ZONE_SPIN_UP_END", 10001);
    PyModule_AddIntConstant(mod, "LOT_LOAD_POSTURE_GRAPH_BEGIN", 10002);
    PyModule_AddIntConstant(mod, "LOT_LOAD_POSTURE_GRAPH_END", 10003);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_ZONE_LOAD_BEGIN", 10004);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_ZONE_LOAD_END", 10005);
    PyModule_AddIntConstant(mod, "LOT_LOAD_SITUATIONS_BEGIN", 10006);
    PyModule_AddIntConstant(mod, "LOT_LOAD_SITUATIONS_END", 10007);
    PyModule_AddIntConstant(mod, "LOT_LOAD_SIM_SPAWNER_BEGIN", 10008);
    PyModule_AddIntConstant(mod, "LOT_LOAD_SIM_SPAWNER_END", 10009);
    PyModule_AddIntConstant(mod, "LOT_LOAD_RESTORE_CAREER_BEGIN", 10010);
    PyModule_AddIntConstant(mod, "LOT_LOAD_RESTORE_CAREER_END", 10011);
    PyModule_AddIntConstant(mod, "LOT_LOAD_HITTING_THEIR_MARKS_BEGIN", 10012);
    PyModule_AddIntConstant(mod, "LOT_LOAD_HITTING_THEIR_MARKS_END", 10013);
    PyModule_AddIntConstant(mod, "LOT_LOAD_WAIT_FOR_SIM_SPAWNER_SERVICE_BEGIN", 10014);
    PyModule_AddIntConstant(mod, "LOT_LOAD_WAIT_FOR_SIM_SPAWNER_SERVICE_END", 10015);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_SETUP_PORTAL_BEGIN", 10016);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_SETUP_PORTAL_END", 10017);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_DOOR_SETUP_BEGIN", 10018);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_DOOR_SETUP_END", 10019);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_HOUSEHOLD_BEGIN", 10020);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_HOUSEHOLD_END", 10021);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_PREMADE_SIM_FIXUP_BEGIN", 10022);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_PREMADE_SIM_FIXUP_END", 10023);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_SIMINFO_FIXUP_BEGIN", 10024);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_SIMINFO_FIXUP_END", 10025);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_SPAWN_SIMS_STATE_BEGIN", 10026);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_SPAWN_SIMS_STATE_END", 10027);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_INVENTORY_FIXUP_BEGIN", 10028);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_INVENTORY_FIXUP_END", 10029);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_PREROLL_BEGIN", 10030);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_PREROLL_END", 10031);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_FINALIZE_OBJECTS_BEGIN", 10032);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_FINALIZE_OBJECTS_END", 10033);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_SURFACE_PORTALS_BEGIN", 10034);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_SURFACE_PORTALS_END", 10035);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_FINAL_PLAYABLE_STATE_BEGIN", 10036);
    PyModule_AddIntConstant(mod, "LOT_LOAD_ON_FINAL_PLAYABLE_STATE_END", 10037);

    // Provide lightweight clean-room Key and Resource types matching the public API.
    PyRun_SimpleString(
        "class _OpenTS4ResKey:\n"
        "    __slots__ = ('type', 'instance', 'group')\n"
        "    def __init__(self, type=0, instance=0, group=0):\n"
        "        self.type = int(type)\n"
        "        self.instance = int(instance)\n"
        "        self.group = int(group)\n"
        "    def __hash__(self): return hash((self.type, self.instance, self.group))\n"
        "    def __eq__(self, o):\n"
        "        return isinstance(o, _OpenTS4ResKey) and (self.type, self.instance, self.group) == (o.type, o.instance, o.group)\n"
        "    def __repr__(self): return 'Key(0x%08x, 0x%08x, 0x%016x)' % (self.type, self.group, self.instance)\n"
        "    def clone(self): return _OpenTS4ResKey(self.type, self.instance, self.group)\n"
        "    @classmethod\n"
        "    def hash64(cls, name, type=0, group=0):\n"
        "        import _hashutil\n"
        "        return cls(type, _hashutil.hash64(name), group)\n"
        "class _OpenTS4Resource:\n"
        "    def __init__(self, key=None, data=b'', *a, **k):\n"
        "        self.key = key\n"
        "        self.data = data if isinstance(data, (bytes, bytearray)) else b''\n"
        "    def open(self, mode='rb'):\n"
        "        import io\n"
        "        return io.BytesIO(self.data)\n"
        "    def read(self): return self.data\n"
        "    def __bytes__(self): return bytes(self.data)\n"
    );
    PyObject* main_mod = PyImport_AddModule("__main__");
    if (main_mod) {
        PyObject* key_cls = PyObject_GetAttrString(main_mod, "_OpenTS4ResKey");
        if (key_cls) PyModule_AddObject(mod, "Key", key_cls);
        PyObject* res_cls = PyObject_GetAttrString(main_mod, "_OpenTS4Resource");
        if (res_cls) PyModule_AddObject(mod, "Resource", res_cls);
    }

    return mod;
}

} // namespace

bool register_resourceman_shim() {
    return PyImport_AppendInittab("_resourceman", &PyInit__resourceman) != -1;
}

} // namespace opents4::runtime::py_shims

#endif
