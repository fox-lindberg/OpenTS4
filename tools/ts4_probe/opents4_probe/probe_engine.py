"""
opents4_probe/probe_engine.py

Read-only inspection of live high-level simulation state inside The Sims 4:
registered console/cheat commands, active services, tuning instance managers
(with instance counts), and current zone/client snapshot metadata.
"""

from .io_util import safe_repr


def _collect_commands():
    """Inspect sims4.commands registry without mutating or invoking commands."""
    out = {"available": False, "commands": []}
    try:
        import sims4.commands as sc
        out["available"] = True
        # Sims 4 tracks registered handlers in a private command table inside _commands.
        for attr in ("command_type", "CommandType", "handler_table"):
            if hasattr(sc, attr):
                out["has_" + attr] = True

        # Check native _commands module attributes for introspection hooks.
        try:
            import _commands
            out["native_commands_attrs"] = sorted(dir(_commands))
        except Exception as exc:
            out["native_commands_error"] = safe_repr(exc)

        # If sims4.commands exposes a dictionary of handlers, list keys + metadata.
        for cand_name in dir(sc):
            val = getattr(sc, cand_name, None)
            if isinstance(val, dict) and val:
                sample_keys = [str(k) for k in list(val.keys())[:5]]
                out.setdefault("module_dicts", {})[cand_name] = {
                    "count": len(val),
                    "sample_keys": sample_keys,
                }
    except Exception as exc:
        out["error"] = safe_repr(exc)
    return out


def _collect_services():
    """Inspect registered services and tuning instance managers (counts only)."""
    out = {"available": False, "services": {}, "instance_managers": {}}
    try:
        import services
        out["available"] = True

        for attr_name in sorted(dir(services)):
            if not attr_name.endswith("_service") and not attr_name.endswith("_manager"):
                continue
            getter = getattr(services, attr_name, None)
            if not callable(getter):
                continue
            # Calling parameterless service getters is read-only in Sims 4.
            try:
                inst = getter()
            except TypeError:
                out["services"][attr_name] = {"requires_args": True}
                continue
            except Exception as exc:
                out["services"][attr_name] = {"error": safe_repr(exc)}
                continue

            if inst is None:
                out["services"][attr_name] = {"instance": None}
                continue

            info = {
                "class": type(inst).__name__,
                "module": type(inst).__module__,
            }
            if hasattr(inst, "types") and isinstance(inst.types, dict):
                info["tuned_type_count"] = len(inst.types)
            out["services"][attr_name] = info

        # Attempt detailed counts from instance_manager_service.
        try:
            im_svc = services.get_instance_manager_service() if hasattr(services, "get_instance_manager_service") else None
            if im_svc is not None and hasattr(im_svc, "get_instance_managers"):
                pass
            if hasattr(services, "get_instance_manager"):
                from sims4.resources import Types
                for type_member in sorted(Types, key=lambda t: t.name):
                    try:
                        mgr = services.get_instance_manager(type_member)
                        if mgr is not None and hasattr(mgr, "types"):
                            out["instance_managers"][type_member.name] = {
                                "type_id": int(type_member),
                                "manager_class": type(mgr).__name__,
                                "loaded_count": len(mgr.types),
                            }
                    except Exception:
                        continue
        except Exception as exc:
            out["instance_managers_error"] = safe_repr(exc)
    except Exception as exc:
        out["error"] = safe_repr(exc)
    return out


def _collect_zone_info():
    """Capture non-sensitive metadata about the currently loaded zone, if any."""
    info = {"loaded": False}
    try:
        import services
        zone = services.current_zone()
        if zone is None:
            return info
        info["loaded"] = True
        info["zone_id"] = getattr(zone, "id", None)
        info["lot_id"] = getattr(getattr(zone, "lot", None), "lot_id", None)
        info["is_zone_running"] = bool(getattr(zone, "is_zone_running", False))
        info["is_in_build_buy"] = bool(getattr(zone, "is_in_build_buy", False))
        info["sim_count"] = len(services.sim_info_manager().get_all()) if services.sim_info_manager() else 0
        info["object_count"] = len(services.object_manager().get_all()) if services.object_manager() else 0
    except Exception as exc:
        info["error"] = safe_repr(exc)
    return info


def collect_engine_snapshot():
    """Return a combined read-only snapshot of live engine state."""
    return {
        "commands": _collect_commands(),
        "services": _collect_services(),
        "zone": _collect_zone_info(),
    }
