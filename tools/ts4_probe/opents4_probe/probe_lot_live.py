"""
opents4_probe/probe_lot_live.py

Read-only snapshot of the live active lot, spawned objects, and active
household Sims. Captures exact runtime ground truth (transforms, geometry and
material states, CASP outfit part_ids, skin_tone, motives, buffs, interactions)
to verify OpenTS4's rendering and simulation parity.
"""

from .io_util import safe_repr


def _vec3_dict(v):
    if v is None:
        return None
    return {
        "x": float(getattr(v, "x", 0.0)),
        "y": float(getattr(v, "y", 0.0)),
        "z": float(getattr(v, "z", 0.0)),
    }


def _quat_dict(q):
    if q is None:
        return None
    return {
        "x": float(getattr(q, "x", 0.0)),
        "y": float(getattr(q, "y", 0.0)),
        "z": float(getattr(q, "z", 0.0)),
        "w": float(getattr(q, "w", 1.0)),
    }


def _collect_object_entry(obj):
    loc = getattr(obj, "location", None)
    xform = getattr(loc, "transform", None) if loc is not None else None
    pos = getattr(xform, "translation", None) or getattr(obj, "position", None)
    ori = getattr(xform, "orientation", None) or getattr(obj, "orientation", None)
    parent = getattr(obj, "parent", None)
    def_obj = getattr(obj, "definition", None)

    return {
        "id": int(getattr(obj, "id", 0)),
        "definition_id": int(getattr(def_obj, "id", 0)) if def_obj is not None else 0,
        "class": type(obj).__name__,
        "pos": _vec3_dict(pos),
        "rot": _quat_dict(ori),
        "scale": float(getattr(obj, "scale", 1.0)),
        "level": int(getattr(loc, "level", 0)) if loc is not None else 0,
        "parent_id": int(getattr(parent, "id", 0)) if parent is not None else 0,
        "geometry_state": int(getattr(obj, "geometry_state", 0) or 0),
        "material_variant": int(getattr(obj, "material_variant", 0) or 0),
        "material_state": safe_repr(getattr(obj, "material_state", None)),
    }


def _collect_sim_entry(si):
    inst = None
    try:
        inst = si.get_sim_instance() if hasattr(si, "get_sim_instance") else None
    except Exception:
        inst = None

    loc = getattr(inst, "location", None) if inst is not None else getattr(si, "location", None)
    xform = getattr(loc, "transform", None) if loc is not None else None
    pos = getattr(xform, "translation", None) or (getattr(inst, "position", None) if inst is not None else None)
    ori = getattr(xform, "orientation", None) or (getattr(inst, "orientation", None) if inst is not None else None)

    # Current outfit & CASP part_ids (read-only).
    outfit_parts = []
    outfit_category = None
    try:
        outfits = si.get_outfits() if hasattr(si, "get_outfits") else None
        if outfits is not None:
            cat_idx = outfits.get_current_outfit()
            outfit_category = safe_repr(cat_idx)
            cur = outfits.get_outfit(*cat_idx) if isinstance(cat_idx, tuple) else outfits.get_outfit_for_category(0)
            if cur is not None and getattr(cur, "part_ids", None):
                outfit_parts = [int(p) for p in cur.part_ids]
    except Exception:
        pass

    # Live motives/commodities.
    motives = {}
    try:
        ct = getattr(si, "commodity_tracker", None)
        if ct is not None:
            for c in ct.get_all_commodities():
                cname = getattr(type(c), "__name__", "")
                if cname.startswith("motive_") or cname.startswith("commodity_Motive_"):
                    motives[cname] = round(float(c.get_value()), 2)
    except Exception:
        pass

    # Active buffs.
    buffs = []
    try:
        if hasattr(si, "get_active_buff_types"):
            for bt in si.get_active_buff_types():
                buffs.append(getattr(bt, "__name__", safe_repr(bt)))
    except Exception:
        pass

    # Active interaction queue (when Sim is spawned).
    interactions = []
    try:
        if inst is not None and hasattr(inst, "get_all_running_and_queued_interactions"):
            for ix in inst.get_all_running_and_queued_interactions():
                interactions.append(getattr(type(ix), "__name__", safe_repr(ix)))
    except Exception:
        pass

    return {
        "sim_id": int(getattr(si, "id", 0)),
        "first_name": str(getattr(si, "first_name", "")),
        "last_name": str(getattr(si, "last_name", "")),
        "age": safe_repr(getattr(si, "age", None)),
        "gender": safe_repr(getattr(si, "gender", None)),
        "skin_tone": int(getattr(si, "skin_tone", 0) or 0),
        "pos": _vec3_dict(pos),
        "rot": _quat_dict(ori),
        "level": int(getattr(loc, "level", 0)) if loc is not None else 0,
        "outfit_category": outfit_category,
        "outfit_part_ids": outfit_parts,
        "motives": motives,
        "buffs": sorted(buffs),
        "interactions": interactions,
    }


def collect_live_lot_snapshot():
    """Collect a read-only ground-truth snapshot of the current zone, objects, and Sims."""
    import services

    zone = services.current_zone()
    hh = services.active_household()
    om = services.object_manager()

    objects = []
    if om is not None:
        for obj in list(om.values()):
            try:
                objects.append(_collect_object_entry(obj))
            except Exception:
                continue

    sims = []
    if hh is not None:
        for si in list(hh):
            try:
                sims.append(_collect_sim_entry(si))
            except Exception:
                continue

    return {
        "zone_id": hex(int(getattr(zone, "id", 0))) if zone is not None else "0x0",
        "zone_state": safe_repr(getattr(zone, "_zone_state", None)),
        "world_id": int(getattr(zone, "world_id", 0)) if zone is not None else 0,
        "lot_id": int(getattr(zone, "lot_id", 0)) if zone is not None else 0,
        "household_name": str(getattr(hh, "name", "")) if hh is not None else "",
        "household_funds": int(hh.funds.money) if (hh is not None and hasattr(hh, "funds")) else 0,
        "object_count": len(objects),
        "objects": objects,
        "sim_count": len(sims),
        "sims": sims,
    }
