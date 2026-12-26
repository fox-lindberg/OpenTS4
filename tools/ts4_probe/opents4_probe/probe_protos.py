"""
opents4_probe/probe_protos.py

Introspects compiled protobuf modules in the protocolbuffers package to capture
a clean, machine-readable schema map: messages, fields, types, labels, and enums.
"""

import importlib
import sys
import zipfile


def _extract_enum_descriptor(enum_desc):
    """Serialize a protobuf EnumDescriptor into name -> number pairs."""
    values = {}
    for val in getattr(enum_desc, "values", ()):
        values[val.name] = val.number
    return {
        "full_name": getattr(enum_desc, "full_name", enum_desc.name),
        "values": values,
    }


def _extract_message_descriptor(msg_desc):
    """Serialize a protobuf Descriptor recursively (fields, nested types, enums)."""
    fields = []
    for field in getattr(msg_desc, "fields", ()):
        entry = {
            "name": field.name,
            "number": field.number,
            "type": field.type,
            "label": field.label,
        }
        if field.message_type is not None:
            entry["message_type"] = field.message_type.full_name
        if field.enum_type is not None:
            entry["enum_type"] = field.enum_type.full_name
        fields.append(entry)

    nested_messages = {}
    for nested in getattr(msg_desc, "nested_types", ()):
        nested_messages[nested.name] = _extract_message_descriptor(nested)

    nested_enums = {}
    for enum_desc in getattr(msg_desc, "enum_types", ()):
        nested_enums[enum_desc.name] = _extract_enum_descriptor(enum_desc)

    return {
        "full_name": getattr(msg_desc, "full_name", msg_desc.name),
        "fields": fields,
        "nested_messages": nested_messages,
        "nested_enums": nested_enums,
    }


def _discover_pb_modules():
    """Find protocolbuffers.*_pb2 module names from loaded modules and generated.zip."""
    names = set()
    for mod_name in list(sys.modules.keys()):
        if mod_name.startswith("protocolbuffers.") and mod_name.endswith("_pb2"):
            names.add(mod_name)

    for entry in sys.path:
        if isinstance(entry, str) and entry.lower().endswith("generated.zip"):
            try:
                with zipfile.ZipFile(entry, "r") as zf:
                    for member in zf.namelist():
                        if member.startswith("protocolbuffers/") and member.endswith("_pb2.pyc"):
                            mod_name = member[:-4].replace("/", ".")
                            names.add(mod_name)
            except Exception:
                pass
    return sorted(names)


def collect_proto_snapshot():
    """Collect schema descriptors for every discoverable *_pb2 module."""
    modules_out = {}
    errors = {}
    for mod_name in _discover_pb_modules():
        try:
            mod = sys.modules.get(mod_name)
            if mod is None:
                mod = importlib.import_module(mod_name)
            desc = getattr(mod, "DESCRIPTOR", None)
            if desc is None:
                errors[mod_name] = "missing DESCRIPTOR"
                continue

            messages = {}
            for msg_name, msg_desc in getattr(desc, "message_types_by_name", {}).items():
                messages[msg_name] = _extract_message_descriptor(msg_desc)

            enums = {}
            for enum_name, enum_desc in getattr(desc, "enum_types_by_name", {}).items():
                enums[enum_name] = _extract_enum_descriptor(enum_desc)

            modules_out[mod_name] = {
                "proto_file": getattr(desc, "name", None),
                "package": getattr(desc, "package", None),
                "message_count": len(messages),
                "enum_count": len(enums),
                "messages": messages,
                "enums": enums,
            }
        except Exception as exc:
            errors[mod_name] = str(exc)

    return {
        "module_count": len(modules_out),
        "error_count": len(errors),
        "errors": errors,
        "modules": modules_out,
    }
