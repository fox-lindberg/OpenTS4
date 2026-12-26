"""
opents4_probe/io_util.py

Safe filesystem and JSON serialization helpers for the OpenTS4 engine probe mod.
All writes are strictly scoped to the OpenTS4_Probe directory inside the Sims 4
user data folder (or the workspace fallback) so introspection never disrupts gameplay.
"""

import json
import os
import traceback


# Default subfolder created inside The Sims 4 user data directory.
PROBE_DIR_NAME = "OpenTS4_Probe"


def get_output_dir():
    """Return a writable directory path for probe dumps, creating it if needed."""
    candidates = []

    # Primary: use the game's own user data root when paths module is available.
    try:
        import paths
        user_root = getattr(paths, "USER_DATA_ROOT", None)
        if user_root:
            candidates.append(os.path.join(user_root, PROBE_DIR_NAME))
    except Exception:
        pass

    # Fallback: standard macOS Sims 4 user data folder.
    home = os.path.expanduser("~")
    if home:
        candidates.append(
            os.path.join(home, "Documents", "Electronic Arts", "The Sims 4", PROBE_DIR_NAME)
        )
        candidates.append(os.path.join(home, "OpenTS4", "probe_output"))

    for path in candidates:
        try:
            os.makedirs(path, exist_ok=True)
            return path
        except Exception:
            continue

    raise RuntimeError("Could not create any writable output directory for OpenTS4_Probe")


def write_json(filename, payload):
    """Write a JSON document with deterministic formatting and UTF-8 encoding."""
    out_dir = get_output_dir()
    full_path = os.path.join(out_dir, filename)
    with open(full_path, "w", encoding="utf-8") as handle:
        json.dump(payload, handle, indent=2, sort_keys=True, default=safe_repr)
    return full_path


def append_log(message):
    """Append a timestamp-free diagnostic line to probe.log without raising."""
    try:
        out_dir = get_output_dir()
        full_path = os.path.join(out_dir, "probe.log")
        with open(full_path, "a", encoding="utf-8") as handle:
            handle.write(str(message) + "\n")
    except Exception:
        pass


def safe_repr(obj):
    """Convert arbitrary runtime objects to a bounded string representation."""
    try:
        text = repr(obj)
    except Exception as exc:
        text = "<repr failed: %s>" % (exc,)
    if len(text) > 300:
        return text[:297] + "..."
    return text


def format_exception(exc):
    """Return a compact traceback string for recording non-fatal probe errors."""
    return "".join(traceback.format_exception(type(exc), exc, exc.__traceback__))
