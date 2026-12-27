"""
opents4_probe/probe_boot.py

Read-only snapshot of loaded Python module order, ServiceManager services,
ZoneSpinUpService state, and registered sims4.commands counts at probe time.
"""

import sys

from .io_util import safe_repr


def collect_boot_snapshot():
    """Capture module load inventory, active services, and zone spin-up metadata."""
    svc_info = {}
    zone_info = {}
    cmd_count = 0

    try:
        import services
        sm = getattr(services, "service_manager", None) or getattr(services, "_global_service_manager", None)
        if sm is not None:
            for attr in sorted(dir(sm)):
                if attr.startswith("_"):
                    continue
                val = getattr(sm, attr, None)
                if val is not None and not callable(val):
                    svc_info[attr] = type(val).__name__

        zone = services.current_zone()
        if zone is not None:
            sus = getattr(zone, "zone_spin_up_service", None)
            zone_info = {
                "zone_id": hex(int(getattr(zone, "id", 0))),
                "zone_state": safe_repr(getattr(zone, "_zone_state", None)),
                "is_zone_running": bool(getattr(zone, "is_zone_running", False)),
                "spin_up_state": safe_repr(getattr(sus, "_current_state", None)) if sus is not None else None,
            }
    except Exception as exc:
        svc_info["_error"] = safe_repr(exc)

    try:
        import sims4.commands
        cmd_count = len(getattr(sims4.commands, "_command_aliases", {}))
    except Exception:
        pass

    return {
        "sys_modules_count": len(sys.modules),
        "sys_modules_sample": sorted(sys.modules.keys())[:250],
        "services": svc_info,
        "zone": zone_info,
        "registered_command_aliases": cmd_count,
    }
