// src/runtime/py_shim_host.cpp
//
// Thin orchestrator initializing the optional embedded Python 3.7 interpreter
// and registering OpenTS4's modular clean-room C-extension shims.

#include "runtime/py_shim_host.hpp"

#ifdef OPENTS4_ENABLE_PYTHON37

#include "runtime/py_shims/py_shims.hpp"

#define PY_SSIZE_T_CLEAN
#include <Python.h>

namespace opents4::runtime {

PythonShimHost::~PythonShimHost() {
    if (initialized_) {
        Py_FinalizeEx();
        py_shims::set_active_host(nullptr);
        initialized_ = false;
    }
}

bool PythonShimHost::initialize(std::string& error) {
    if (initialized_) {
        return true;
    }
    py_shims::set_active_host(&host_);
    if (!py_shims::register_core_shims() ||
        !py_shims::register_resourceman_shim() ||
        !py_shims::register_animation_shim() ||
        !py_shims::register_common_types_shim() ||
        !py_shims::register_math_geo_shims() ||
        !py_shims::register_runtime_util_shims() ||
        !py_shims::register_sim_stub_shims() ||
        !py_shims::register_tuning_shim() ||
        !py_shims::register_world_native_shims()) {
        error = "Failed registering OpenTS4 native modules in Python inittab";
        return false;
    }
    Py_InitializeEx(0);
    if (!Py_IsInitialized()) {
        error = "Py_InitializeEx failed";
        return false;
    }
    initialized_ = true;
    return true;
}

bool PythonShimHost::run_string(const std::string& code, std::string& error) {
    if (!initialized_) {
        error = "PythonShimHost not initialized";
        return false;
    }
    if (PyRun_SimpleString(code.c_str()) != 0) {
        error = "Python execution returned an error";
        return false;
    }
    return true;
}

bool PythonShimHost::set_bytes_global(
    const std::string& name,
    std::span<const uint8_t> bytes,
    std::string& error
) {
    if (!initialized_) {
        error = "PythonShimHost not initialized";
        return false;
    }
    PyObject* main_mod = PyImport_AddModule("__main__");
    if (!main_mod) {
        error = "Failed to access Python __main__ module";
        return false;
    }
    PyObject* py_bytes = PyBytes_FromStringAndSize(
        reinterpret_cast<const char*>(bytes.data()),
        static_cast<Py_ssize_t>(bytes.size())
    );
    if (!py_bytes) {
        error = "Failed to allocate Python bytes object";
        return false;
    }
    const int rc = PyObject_SetAttrString(main_mod, name.c_str(), py_bytes);
    Py_DECREF(py_bytes);
    if (rc != 0) {
        error = "Failed to set Python global '" + name + "'";
        return false;
    }
    return true;
}

} // namespace opents4::runtime

#else

namespace opents4::runtime {

PythonShimHost::~PythonShimHost() = default;

bool PythonShimHost::initialize(std::string& error) {
    error = "OpenTS4 was built without OPENTS4_ENABLE_PYTHON37";
    return false;
}

bool PythonShimHost::run_string(const std::string&, std::string& error) {
    error = "OpenTS4 was built without OPENTS4_ENABLE_PYTHON37";
    return false;
}

bool PythonShimHost::set_bytes_global(const std::string&, std::span<const uint8_t>, std::string& error) {
    error = "OpenTS4 was built without OPENTS4_ENABLE_PYTHON37";
    return false;
}

} // namespace opents4::runtime

#endif
