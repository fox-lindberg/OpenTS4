"""
opents4_probe/probe_omega.py

Non-invasive recorder for live _omega.send traffic between Maxis Python and
the native client. Preserves the exact original call and return value while
logging compact event metadata (timestamp, session_id, msg_id, enum name,
byte length, and hex preview) to a bounded buffer flushed to omega_trace.json.
"""

import time

from .io_util import append_log, write_json


_MAX_EVENTS = 2000
_orig_send = None
_active = False
_events = []
_msg_names = {}
_t0 = 0.0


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


def _wrapped_send(session_id, msg_id, payload, *args, **kwargs):
    if _active and len(_events) < _MAX_EVENTS:
        try:
            raw_len = len(payload) if payload is not None else 0
            hex_head = ""
            if isinstance(payload, (bytes, bytearray)):
                hex_head = payload[:48].hex()
            _events.append({
                "t": round(time.time() - _t0, 4),
                "session_id": int(session_id),
                "msg_id": int(msg_id),
                "msg_name": _msg_names.get(int(msg_id), "UNKNOWN_%d" % int(msg_id)),
                "bytes": int(raw_len),
                "hex_head": hex_head,
            })
        except Exception:
            pass
    return _orig_send(session_id, msg_id, payload, *args, **kwargs)


def start_omega_trace():
    """Install the non-invasive _omega.send hook and reset the ring buffer."""
    global _orig_send, _active, _events, _msg_names, _t0
    import _omega

    if not _msg_names:
        _msg_names = _build_msg_name_map()
    if _orig_send is None:
        _orig_send = _omega.send
        _omega.send = _wrapped_send

    _events = []
    _t0 = time.time()
    _active = True
    append_log("[OpenTS4 Probe] _omega.send trace started (cap=%d)" % _MAX_EVENTS)
    return True


def stop_omega_trace():
    """Pause recording and flush captured _omega.send events to omega_trace.json."""
    global _active
    _active = False

    # Summarize counts per msg_name for quick scanning.
    counts = {}
    for ev in _events:
        nm = ev.get("msg_name", "UNKNOWN")
        counts[nm] = counts.get(nm, 0) + 1

    out_path = write_json("omega_trace.json", {
        "event_count": len(_events),
        "max_events": _MAX_EVENTS,
        "counts_by_message": counts,
        "events": _events,
    })
    append_log("[OpenTS4 Probe] _omega.send trace stopped -> %s (%d events)" % (out_path, len(_events)))
    return out_path, len(_events)
