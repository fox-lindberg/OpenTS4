"""
opents4_probe/probe_omega.py

Non-invasive recorder for live client-server wire traffic between Maxis Python
and the native client. Hooks multiple layers because callers often cache a
direct reference to `_omega.send` at import time:
  - `_omega.send` (low-level C extension entry point)
  - `omega.send` (Python wrapper, if present)
  - `server.client.Client.send_message` (high-level protobuf message dispatch)
  - `distributor.system.Distributor.add_op` (op-level updates pushed to clients)
  - `distributor.system.Distributor.send_event` (broadcast distributor events)
Preserves the exact original calls and return values while logging compact
metadata to a bounded buffer flushed to omega_trace.json.
"""

import time

from .io_util import append_log, write_json


_MAX_EVENTS = 2000
_active = False
_events = []
_msg_names = {}
_t0 = 0.0
_installed_hooks = []  # List of (owner, attr_name, orig_fn)
_hook_status = {}


def _build_msg_name_map():
    """Map numeric MSG_* constants from protocolbuffers.Consts_pb2 to names."""
    names = {}
    try:
        from protocolbuffers import Consts_pb2
        for attr in dir(Consts_pb2):
            if attr.startswith("MSG_"):
                val = getattr(Consts_pb2, attr, None)
                if isinstance(val, int):
                    names[val] = attr
    except Exception:
        pass
    return names


def _record(source, session_id=0, msg_id=0, msg_name=None, byte_len=0, hex_head="", extra=None):
    """Append a bounded trace event while recording is active."""
    if not _active or len(_events) >= _MAX_EVENTS:
        return
    try:
        ev = {
            "t": round(time.time() - _t0, 4),
            "src": source,
            "session_id": int(session_id),
            "msg_id": int(msg_id),
            "msg_name": msg_name or _msg_names.get(int(msg_id), "UNKNOWN_%d" % int(msg_id)),
            "bytes": int(byte_len),
            "hex_head": hex_head,
        }
        if extra:
            ev["extra"] = extra
        _events.append(ev)
    except Exception:
        pass


def _install(label, owner, attr_name, wrapper_factory):
    """Install a single hook once and record its status."""
    key = "%s.%s" % (label, attr_name)
    if any(o is owner and a == attr_name for o, a, _ in _installed_hooks):
        _hook_status[key] = "already_hooked"
        return
    orig = getattr(owner, attr_name, None)
    if orig is None or not callable(orig):
        _hook_status[key] = "missing"
        return
    try:
        setattr(owner, attr_name, wrapper_factory(orig))
        _installed_hooks.append((owner, attr_name, orig))
        _hook_status[key] = "ok"
    except Exception as exc:
        _hook_status[key] = "error: %s" % exc


def _make_omega_send_wrapper(source_name):
    def factory(orig):
        def wrapped(session_id, msg_id, payload, *args, **kwargs):
            raw_len = len(payload) if payload is not None else 0
            hex_head = ""
            if isinstance(payload, (bytes, bytearray)):
                hex_head = payload[:48].hex()
            _record(source_name, session_id=session_id, msg_id=msg_id,
                    byte_len=raw_len, hex_head=hex_head)
            return orig(session_id, msg_id, payload, *args, **kwargs)
        return wrapped
    return factory


def _make_client_send_wrapper(orig):
    def wrapped(self, msg_id, msg, *args, **kwargs):
        byte_len = 0
        hex_head = ""
        extra = type(msg).__name__ if msg is not None else ""
        try:
            if hasattr(msg, "ByteSize"):
                byte_len = int(msg.ByteSize())
            elif isinstance(msg, (bytes, bytearray)):
                byte_len = len(msg)
                hex_head = msg[:48].hex()
        except Exception:
            pass
        sid = getattr(self, "id", 0) or 0
        _record("Client.send_message", session_id=sid, msg_id=msg_id,
                byte_len=byte_len, hex_head=hex_head, extra=extra)
        return orig(self, msg_id, msg, *args, **kwargs)
    return wrapped


def _make_add_op_wrapper(orig):
    def wrapped(self, obj, op, *args, **kwargs):
        op_name = type(op).__name__ if op is not None else "None"
        obj_name = type(obj).__name__ if obj is not None else "None"
        _record("Distributor.add_op", msg_name=op_name, extra=obj_name)
        return orig(self, obj, op, *args, **kwargs)
    return wrapped


def _make_send_event_wrapper(orig):
    def wrapped(self, msg_id, msg, *args, **kwargs):
        extra = type(msg).__name__ if msg is not None else ""
        _record("Distributor.send_event", msg_id=msg_id, extra=extra)
        return orig(self, msg_id, msg, *args, **kwargs)
    return wrapped


def start_omega_trace():
    """Install non-invasive multi-layer wire hooks and reset the ring buffer."""
    global _active, _events, _msg_names, _t0

    if not _msg_names:
        _msg_names = _build_msg_name_map()

    # Low-level C extension hook
    try:
        import _omega
        _install("_omega", _omega, "send", _make_omega_send_wrapper("_omega.send"))
    except Exception as exc:
        _hook_status["_omega.send"] = "import_error: %s" % exc

    # Python wrapper module hook (if game uses omega.py)
    try:
        import omega
        _install("omega", omega, "send", _make_omega_send_wrapper("omega.send"))
    except Exception as exc:
        _hook_status["omega.send"] = "import_error: %s" % exc

    # High-level Client.send_message hook (catches cached _omega.send callers)
    try:
        from server.client import Client
        _install("Client", Client, "send_message", _make_client_send_wrapper)
    except Exception as exc:
        _hook_status["Client.send_message"] = "import_error: %s" % exc

    # Distributor op-level hooks (catches simulation -> client visual/UI ops)
    try:
        from distributor.system import Distributor
        _install("Distributor", Distributor, "add_op", _make_add_op_wrapper)
        _install("Distributor", Distributor, "send_event", _make_send_event_wrapper)
    except Exception as exc:
        _hook_status["Distributor"] = "import_error: %s" % exc

    _events = []
    _t0 = time.time()
    _active = True
    append_log("[OpenTS4 Probe] wire trace started (cap=%d) hooks=%s" % (_MAX_EVENTS, _hook_status))
    return True


def stop_omega_trace():
    """Pause recording and flush captured wire events to omega_trace.json."""
    global _active
    _active = False

    # Summarize counts per source and msg_name for quick scanning.
    counts = {}
    counts_by_src = {}
    for ev in _events:
        nm = ev.get("msg_name", "UNKNOWN")
        src = ev.get("src", "UNKNOWN")
        counts[nm] = counts.get(nm, 0) + 1
        counts_by_src[src] = counts_by_src.get(src, 0) + 1

    out_path = write_json("omega_trace.json", {
        "event_count": len(_events),
        "max_events": _MAX_EVENTS,
        "hook_status": _hook_status,
        "counts_by_source": counts_by_src,
        "counts_by_message": counts,
        "events": _events,
    })
    append_log("[OpenTS4 Probe] wire trace stopped -> %s (%d events)" % (out_path, len(_events)))
    return out_path, len(_events)
