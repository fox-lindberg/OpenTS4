"""
opents4_probe/__init__.py

OpenTS4 read-only engine introspection mod entry point.
Registers console/cheat commands that snapshot the live Python 3.7 simulation
runtime, native C-extension API surface, protobuf schemas, and service/tuning
state into JSON files under <Sims4UserData>/OpenTS4_Probe/.
"""

import sims4.commands

from .io_util import append_log, format_exception, get_output_dir, write_json
from .probe_boot import collect_boot_snapshot
from .probe_c_ext import collect_c_ext_snapshot
from .probe_engine import collect_engine_snapshot
from .probe_lot_live import collect_live_lot_snapshot
from .probe_omega import start_omega_trace, stop_omega_trace
from .probe_protos import collect_proto_snapshot
from .probe_runtime import collect_runtime_snapshot


def _emit(connection, text):
    """Print status output to the in-game cheat console when available."""
    try:
        output = sims4.commands.CheatOutput(connection)
        output(text)
    except Exception:
        pass
    append_log(text)


def _run_probe(connection, filename, collector, label):
    """Run one collector safely, writing its JSON output and reporting status."""
    try:
        data = collector()
        out_path = write_json(filename, data)
        _emit(connection, "[OpenTS4 Probe] %s -> %s" % (label, out_path))
        return True
    except Exception as exc:
        _emit(connection, "[OpenTS4 Probe] ERROR in %s: %s" % (label, exc))
        append_log(format_exception(exc))
        return False


@sims4.commands.Command("opents4.probe.runtime", command_type=sims4.commands.CommandType.Live)
def cmd_probe_runtime(_connection=None):
    """Dump Python runtime environment, sys.path, builtins, and module inventory."""
    _run_probe(_connection, "runtime.json", collect_runtime_snapshot, "runtime")


@sims4.commands.Command("opents4.probe.cext", command_type=sims4.commands.CommandType.Live)
def cmd_probe_cext(_connection=None):
    """Dump native C-extension module attributes, signatures, types, and docstrings."""
    _run_probe(_connection, "c_extensions.json", collect_c_ext_snapshot, "c_extensions")


@sims4.commands.Command("opents4.probe.protos", command_type=sims4.commands.CommandType.Live)
def cmd_probe_protos(_connection=None):
    """Dump all compiled protobuf message and enum descriptors."""
    _run_probe(_connection, "protobufs.json", collect_proto_snapshot, "protobufs")


@sims4.commands.Command("opents4.probe.engine", command_type=sims4.commands.CommandType.Live)
def cmd_probe_engine(_connection=None):
    """Dump registered commands metadata, services, tuning counts, and zone summary."""
    _run_probe(_connection, "engine.json", collect_engine_snapshot, "engine")


@sims4.commands.Command("opents4.probe.live", command_type=sims4.commands.CommandType.Live)
def cmd_probe_live(_connection=None):
    """Dump live active lot objects, Sim positions, outfits, motives, buffs, and interactions."""
    _run_probe(_connection, "live_lot.json", collect_live_lot_snapshot, "live_lot")


@sims4.commands.Command("opents4.probe.boot", command_type=sims4.commands.CommandType.Live)
def cmd_probe_boot(_connection=None):
    """Dump loaded module inventory, active services, and zone spin-up metadata."""
    _run_probe(_connection, "boot_trace.json", collect_boot_snapshot, "boot_trace")


@sims4.commands.Command("opents4.probe.omega.start", command_type=sims4.commands.CommandType.Live)
def cmd_probe_omega_start(_connection=None):
    """Start non-invasively recording live _omega.send messages."""
    try:
        start_omega_trace()
        _emit(_connection, "[OpenTS4 Probe] _omega.send trace STARTED. Play for a bit, then run opents4.probe.omega.stop")
    except Exception as exc:
        _emit(_connection, "[OpenTS4 Probe] ERROR starting omega trace: %s" % (exc,))
        append_log(format_exception(exc))


@sims4.commands.Command("opents4.probe.omega.stop", command_type=sims4.commands.CommandType.Live)
def cmd_probe_omega_stop(_connection=None):
    """Stop recording and write captured _omega.send messages to omega_trace.json."""
    try:
        out_path, count = stop_omega_trace()
        _emit(_connection, "[OpenTS4 Probe] _omega.send trace STOPPED (%d events) -> %s" % (count, out_path))
    except Exception as exc:
        _emit(_connection, "[OpenTS4 Probe] ERROR stopping omega trace: %s" % (exc,))
        append_log(format_exception(exc))


@sims4.commands.Command("opents4.probe", command_type=sims4.commands.CommandType.Live)
def cmd_probe_all(_connection=None):
    """Run every read-only probe and write all JSON snapshots to OpenTS4_Probe/."""
    _emit(_connection, "[OpenTS4 Probe] Starting full snapshot into %s" % (get_output_dir(),))
    _run_probe(_connection, "runtime.json", collect_runtime_snapshot, "runtime")
    _run_probe(_connection, "c_extensions.json", collect_c_ext_snapshot, "c_extensions")
    _run_probe(_connection, "protobufs.json", collect_proto_snapshot, "protobufs")
    _run_probe(_connection, "engine.json", collect_engine_snapshot, "engine")
    _run_probe(_connection, "boot_trace.json", collect_boot_snapshot, "boot_trace")
    _run_probe(_connection, "live_lot.json", collect_live_lot_snapshot, "live_lot")
    _emit(_connection, "[OpenTS4 Probe] Done.")
