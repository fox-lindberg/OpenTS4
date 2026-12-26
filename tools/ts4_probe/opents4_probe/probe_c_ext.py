"""
opents4_probe/probe_c_ext.py

Read-only introspection of native C-extension modules exposed by Simulation.dylib
into the embedded Python 3.7 runtime. Records every attribute, callable, type,
constant, and docstring without invoking game-mutating functions.
"""

import importlib
import inspect
import sys

from .io_util import safe_repr


# Known native modules spotted in Simulation.dylib strings.
KNOWN_NATIVE_MODULES = (
    "_animation",
    "_areaops",
    "_buildbuy",
    "_cas",
    "_cmsg",
    "_commands",
    "_common_types",
    "_debugvis",
    "_filemonitor",
    "_footprints",
    "_geometry",
    "_hashutil",
    "_kingdom",
    "_line_of_sight",
    "_lot",
    "_math",
    "_mdz",
    "_net_proto2___python",
    "_omega",
    "_pathing",
    "_perf_api",
    "_persistence_module",
    "_persistence_primitives",
    "_placement",
    "_profanity_filter",
    "_profiler",
    "_pythonutils",
    "_resourceman",
    "_routing",
    "_sims4_collections",
    "_telemetry",
    "_terrain",
    "_trace",
    "_weakrefset",
    "_zone",
)


def _describe_member(obj):
    """Describe a single attribute or member safely without invoking it."""
    kind = type(obj).__name__
    info = {
        "type": kind,
        "callable": callable(obj),
    }

    doc = getattr(obj, "__doc__", None)
    if isinstance(doc, str) and doc.strip():
        info["doc"] = doc.strip()[:1000]

    # Capture Python-visible signatures when available (some C funcs omit them).
    if callable(obj):
        try:
            sig = inspect.signature(obj)
            info["signature"] = str(sig)
        except Exception:
            pass

    # For simple scalar constants, store the exact value.
    if isinstance(obj, (bool, int, float, str)):
        info["value"] = obj
    elif obj is None:
        info["value"] = None
    elif isinstance(obj, bytes):
        info["value_bytes_len"] = len(obj)

    # For classes/types exposed by C extensions, record public member names.
    if inspect.isclass(obj):
        members = {}
        for sub_name in sorted(dir(obj)):
            if sub_name.startswith("__") and sub_name.endswith("__"):
                continue
            try:
                sub_val = getattr(obj, sub_name)
                members[sub_name] = type(sub_val).__name__
            except Exception as exc:
                members[sub_name] = "<error: %s>" % (exc,)
        info["members"] = members

    return info


def _discover_target_modules():
    """Combine known native module names with loaded builtin/native modules."""
    targets = set(KNOWN_NATIVE_MODULES)
    for name in sys.builtin_module_names:
        targets.add(name)
    for name, mod in list(sys.modules.items()):
        if mod is None:
            continue
        mod_file = getattr(mod, "__file__", None)
        if name.startswith("_") and not mod_file:
            targets.add(name)
        elif isinstance(mod_file, str) and (
            mod_file.endswith(".so") or mod_file.endswith(".dylib")
        ):
            targets.add(name)
    return sorted(targets)


def collect_c_ext_snapshot():
    """Introspect every discoverable native C-extension module safely."""
    results = {}
    summary = {
        "discovered_count": 0,
        "loaded_ok": 0,
        "unavailable": 0,
    }

    for name in _discover_target_modules():
        summary["discovered_count"] += 1
        mod = sys.modules.get(name)
        loaded_via = "sys.modules"
        if mod is None:
            try:
                mod = importlib.import_module(name)
                loaded_via = "importlib"
            except Exception as exc:
                summary["unavailable"] += 1
                results[name] = {
                    "loaded": False,
                    "error": safe_repr(exc),
                }
                continue

        summary["loaded_ok"] += 1
        attrs = {}
        for attr_name in sorted(dir(mod)):
            if attr_name in ("__builtins__", "__cached__", "__loader__", "__spec__"):
                continue
            try:
                obj = getattr(mod, attr_name)
                attrs[attr_name] = _describe_member(obj)
            except Exception as exc:
                attrs[attr_name] = {"error": safe_repr(exc)}

        results[name] = {
            "loaded": True,
            "loaded_via": loaded_via,
            "file": getattr(mod, "__file__", None),
            "doc": (getattr(mod, "__doc__", None) or "")[:1000] or None,
            "attribute_count": len(attrs),
            "attributes": attrs,
        }

    return {
        "summary": summary,
        "modules": results,
    }
