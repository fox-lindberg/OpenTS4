"""
opents4_probe/probe_runtime.py

Captures runtime environment details from The Sims 4's embedded Python engine:
interpreter version, module search paths, built-in module list, and loaded
modules grouped by origin (builtin/C-extension, game zip, or external mod).
"""

import os
import sys

from .io_util import safe_repr


def _classify_module(name, mod):
    """Determine where a loaded module originated without triggering side effects."""
    if name in sys.builtin_module_names:
        return "builtin"
    mod_file = getattr(mod, "__file__", None)
    if not mod_file:
        return "no_file_or_builtin"
    lower = str(mod_file).lower()
    if "simulation.zip" in lower:
        return "simulation_zip"
    if "core.zip" in lower:
        return "core_zip"
    if "base.zip" in lower:
        return "base_zip"
    if "generated.zip" in lower:
        return "generated_zip"
    if "lib-dynload" in lower or lower.endswith(".so") or lower.endswith(".dylib"):
        return "native_dynload"
    if "mods" in lower or ".ts4script" in lower:
        return "mod"
    return "other"


def collect_runtime_snapshot():
    """Collect Python runtime metadata and a categorized inventory of sys.modules."""
    paths_info = {}
    try:
        import paths
        for attr in sorted(dir(paths)):
            if attr.isupper():
                try:
                    paths_info[attr] = safe_repr(getattr(paths, attr))
                except Exception as exc:
                    paths_info[attr] = "<error: %s>" % (exc,)
    except Exception as exc:
        paths_info["_error"] = str(exc)

    modules_by_origin = {}
    for name in sorted(sys.modules.keys()):
        mod = sys.modules.get(name)
        if mod is None:
            continue
        origin = _classify_module(name, mod)
        entry = {
            "name": name,
            "file": getattr(mod, "__file__", None),
        }
        modules_by_origin.setdefault(origin, []).append(entry)

    counts = {}
    for origin, items in sorted(modules_by_origin.items()):
        counts[origin] = len(items)

    return {
        "python_version": sys.version,
        "python_version_info": list(sys.version_info),
        "platform": sys.platform,
        "executable": sys.executable,
        "cwd": os.getcwd(),
        "sys_path": list(sys.path),
        "builtin_module_names": sorted(sys.builtin_module_names),
        "paths_constants": paths_info,
        "module_counts_by_origin": counts,
        "modules_by_origin": modules_by_origin,
    }
