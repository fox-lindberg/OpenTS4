// src/runtime/py_shims/py_shims.hpp
//
// Shared interface for clean-room native C-extension modules registered into
// OpenTS4's embedded Python 3.7 runtime via PyImport_AppendInittab.

#pragma once

#include "runtime/engine_host.hpp"

#ifdef OPENTS4_ENABLE_PYTHON37

namespace opents4::runtime::py_shims {

void set_active_host(EngineHost* host) noexcept;
EngineHost* get_active_host() noexcept;

bool register_core_shims();
bool register_resourceman_shim();
bool register_animation_shim();
bool register_common_types_shim();
bool register_math_geo_shims();
bool register_runtime_util_shims();
bool register_sim_stub_shims();
bool register_tuning_shim();
bool register_world_native_shims();

} // namespace opents4::runtime::py_shims

#endif
