// tools/opents4_pyboot/main.cpp
//
// Clean-room embedded Python 3.7 boot harness for OpenTS4.
// Loads Maxis Python archives, game packages, optional CC Mods (Resource.cfg),
// and optional user .save files strictly at runtime—zero Maxis code or assets
// are hardcoded into OpenTS4.

#include "assets/dbpf.hpp"
#include "protocol/proto_wire.hpp"
#include "runtime/engine_host.hpp"
#include "runtime/py_shim_host.hpp"

#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kSaveGameDataType = 0x0000000Du;

} // namespace

int main(int argc, char** argv) {
    std::string app_dir;
    std::string packs_dir;
    std::string user_dir;
    std::string save_path;
    std::string exec_file;
    int serve_port = 0;
    bool mount_mods = false;
    bool boot_services = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--app-dir" && i + 1 < argc) {
            app_dir = argv[++i];
        } else if (arg == "--packs-dir" && i + 1 < argc) {
            packs_dir = argv[++i];
        } else if (arg == "--user-dir" && i + 1 < argc) {
            user_dir = argv[++i];
        } else if (arg == "--save" && i + 1 < argc) {
            save_path = argv[++i];
        } else if (arg == "--exec-file" && i + 1 < argc) {
            exec_file = argv[++i];
        } else if (arg == "--serve-port" && i + 1 < argc) {
            serve_port = std::stoi(argv[++i]);
        } else if (arg == "--mount-mods") {
            mount_mods = true;
        } else if (arg == "--boot-services") {
            boot_services = true;
        } else if (arg == "--help") {
            std::cout << "Usage: " << argv[0]
                      << " --app-dir <The Sims 4.app/Contents>"
                      << " [--packs-dir <The Sims 4 Packs>]"
                      << " [--user-dir <TS4UserData>] [--mount-mods] [--boot-services]"
                      << " [--exec-file <script.py>] [--serve-port <port>] [--save <Slot_*.save>]\n";
            return 0;
        }
    }

    if (app_dir.empty()) {
        std::cerr << "Error: --app-dir <The Sims 4.app/Contents> is required.\n";
        return 1;
    }

    opents4::runtime::EngineHost host;
    opents4::runtime::EngineMountOptions mount_opts;
    mount_opts.app_contents_dir = app_dir;
    mount_opts.packs_dir = packs_dir;
    mount_opts.user_data_dir = user_dir;
    mount_opts.mount_mods = mount_mods;
    std::string mount_summary;
    if (host.mount_game_data(mount_opts, mount_summary)) {
        std::cout << "[OpenTS4 PyBoot] Mounted: " << mount_summary << '\n';
    }

    // Read raw SaveGameData protobuf (0x0000000D) from the user's .save DBPF if requested.
    std::vector<uint8_t> save_pb_bytes;
    if (!save_path.empty()) {
        opents4::assets::DbpfPackage save_pkg;
        std::string err;
        if (!save_pkg.open(save_path, err)) {
            std::cerr << "[OpenTS4 PyBoot] Failed to open save '" << save_path << "': " << err << '\n';
            return 2;
        }
        bool found = false;
        for (const auto& entry : save_pkg.entries()) {
            if (entry.key.type == kSaveGameDataType) {
                if (!save_pkg.read_entry(entry, save_pb_bytes, err)) {
                    std::cerr << "[OpenTS4 PyBoot] Failed reading SaveGameData: " << err << '\n';
                    return 2;
                }
                std::cout << "[OpenTS4 PyBoot] Save DBPF opened: " << save_pkg.entries().size()
                          << " entries, SaveGameData=" << save_pb_bytes.size() << " bytes\n";
                // Parse real SaveGameData top-level counts using clean-room C++20 ProtoReader.
                {
                    opents4::protocol::ProtoReader pr(save_pb_bytes);
                    opents4::protocol::ProtoField pf;
                    std::string perr;
                    uint64_t guid = 0;
                    size_t n_hoods = 0, n_hh = 0, n_sims = 0, n_zones = 0, n_streets = 0;
                    std::string slot_name;
                    uint64_t slot_id = 0, active_hh = 0;
                    while (pr.read_next(pf, perr)) {
                        switch (pf.field_number) {
                            case 1: guid = pf.varint_value; break;
                            case 2: {
                                opents4::protocol::ProtoReader sr(pf.bytes);
                                opents4::protocol::ProtoField sf;
                                std::string serr;
                                while (sr.read_next(sf, serr)) {
                                    if (sf.field_number == 1) slot_id = sf.fixed64_value;
                                    else if (sf.field_number == 9) {
                                        slot_name.assign(reinterpret_cast<const char*>(sf.bytes.data()), sf.bytes.size());
                                    } else if (sf.field_number == 11) active_hh = sf.varint_value;
                                }
                                break;
                            }
                            case 4: ++n_hoods; break;
                            case 5: ++n_hh; break;
                            case 6: ++n_sims; break;
                            case 7: ++n_zones; break;
                            case 8: ++n_streets; break;
                            default: break;
                        }
                    }
                    if (!perr.empty()) {
                        std::cerr << "[SAVE C++ PARSE ERROR] " << perr << '\n';
                    } else {
                        std::cout << "[SAVE C++] guid=0x" << std::hex << guid
                                  << " slot_id=0x" << slot_id << std::dec
                                  << " name=\"" << slot_name << "\""
                                  << " active_hh=" << active_hh
                                  << " neighborhoods=" << n_hoods
                                  << " households=" << n_hh
                                  << " sims=" << n_sims
                                  << " zones=" << n_zones
                                  << " streets=" << n_streets << '\n';
                    }
                }
                found = true;
                break;
            }
        }
        if (!found) {
            std::cerr << "[OpenTS4 PyBoot] No SaveGameData (0x0000000D) found in save.\n";
        }
    }

    opents4::runtime::PythonShimHost py(host);
    std::string error;
    if (!py.initialize(error)) {
        std::cerr << "Failed to initialize Python 3.7 host: " << error << '\n';
        return 2;
    }

    std::string boot_code =
        "import importlib, os, sys, traceback\n"
        "os.environ['PROTOCOL_BUFFERS_PYTHON_IMPLEMENTATION'] = 'python'\n"
        "if not hasattr(sys, 'argv') or not sys.argv:\n"
        "    sys.argv = ['opents4']\n"
        "app = r'''" + app_dir + "'''\n"
        "roots = [\n"
        "    app + '/Data/Simulation/Gameplay/base.zip/lib',\n"
        "    app + '/Data/Simulation/Gameplay/core.zip',\n"
        "    app + '/Data/Simulation/Gameplay/simulation.zip',\n"
        "    app + '/Python/generated.zip',\n"
        "    app + '/Frameworks/lib-dynload',\n"
        "]\n"
        "for p in reversed(roots):\n"
        "    if p not in sys.path:\n"
        "        sys.path.insert(0, p)\n"
        "for mod_name in ('re', 'sre_compile', 'sre_parse', 'sre_constants', 'enum'):\n"
        "    mod_obj = sys.modules.get(mod_name)\n"
        "    mod_file = str(getattr(mod_obj, '__file__', ''))\n"
        "    if mod_obj is not None and 'The Sims 4.app' not in mod_file:\n"
        "        del sys.modules[mod_name]\n"
        "print('[OpenTS4 PyBoot] Python', sys.version.splitlines()[0])\n"
        "# Populate paths.TUNING_ROOTS dynamically so InstanceTuningManagers can\n"
        "# construct real tuning managers without hardcoding Maxis type tables.\n"
        "try:\n"
        "    import paths as _o4_paths\n"
        "    class _O4TuningRoots(dict):\n"
        "        def __missing__(self, key):\n"
        "            return app + '/Data/Simulation/Data'\n"
        "    _o4_paths.TUNING_ROOTS = _O4TuningRoots()\n"
        "    _o4_paths.DATA_ROOT = app + '/Data/Simulation/Data'\n"
        "    _o4_paths.APP_ROOT = app + '/'\n"
        "except Exception as _e:\n"
        "    print('[OpenTS4 PyBoot] paths init note:', _e)\n"
        "# Bridge google.protobuf pure-python containers onto cpp_message so\n"
        "# sims4.protocol_buffer_utils imports cleanly without the C++ backend.\n"
        "try:\n"
        "    import io as _o4_io, types as _o4_types\n"
        "    from google.protobuf.internal import api_implementation as _o4_api\n"
        "    from google.protobuf.internal import containers as _o4_containers\n"
        "    from google.protobuf.internal import decoder as _o4_pb_dec\n"
        "    from google.protobuf.internal import encoder as _o4_pb_enc\n"
        "    _o4_api._implementation_type = 'python'\n"
        "    _o4_cpp = _o4_types.ModuleType('google.protobuf.internal.cpp_message')\n"
        "    _o4_cpp.RepeatedCompositeContainer = _o4_containers.RepeatedCompositeFieldContainer\n"
        "    _o4_cpp.RepeatedScalarContainer = _o4_containers.RepeatedScalarFieldContainer\n"
        "    sys.modules['google.protobuf.internal.cpp_message'] = _o4_cpp\n"
        "    # EA's vendored google.protobuf 2.x uses StringIO, str tag bytes, and str float/double checks;\n"
        "    # switch them to BytesIO/bytes/struct.unpack_from for Python 3 compatibility.\n"
        "    import struct as _o4_struct\n"
        "    def _o4_make_fp_dec(fmt, stride, wire_type):\n"
        "        def _factory(field_number, is_repeated, is_packed, key, new_default):\n"
        "            if is_packed:\n"
        "                def _decode(buffer, pos, end, message, field_dict):\n"
        "                    value = field_dict.get(key)\n"
        "                    if value is None:\n"
        "                        value = field_dict.setdefault(key, new_default(message))\n"
        "                    endpoint, pos = _o4_pb_dec._DecodeVarint(buffer, pos)\n"
        "                    endpoint += pos\n"
        "                    while pos < endpoint:\n"
        "                        value.append(_o4_struct.unpack_from(fmt, buffer, pos)[0])\n"
        "                        pos += stride\n"
        "                    return pos\n"
        "                return _decode\n"
        "            elif is_repeated:\n"
        "                def _decode(buffer, pos, end, message, field_dict):\n"
        "                    value = field_dict.get(key)\n"
        "                    if value is None:\n"
        "                        value = field_dict.setdefault(key, new_default(message))\n"
        "                    value.append(_o4_struct.unpack_from(fmt, buffer, pos)[0])\n"
        "                    return pos + stride\n"
        "                return _decode\n"
        "            else:\n"
        "                def _decode(buffer, pos, end, message, field_dict):\n"
        "                    field_dict[key] = _o4_struct.unpack_from(fmt, buffer, pos)[0]\n"
        "                    return pos + stride\n"
        "                return _decode\n"
        "        return _factory\n"
        "    _o4_pb_dec.FloatDecoder = _o4_make_fp_dec('<f', 4, 5)\n"
        "    _o4_pb_dec.DoubleDecoder = _o4_make_fp_dec('<d', 8, 1)\n"
        "    from google.protobuf.internal import python_message as _o4_pymsg\n"
        "    class _O4BytesIO(_o4_io.BytesIO):\n"
        "        def write(self, b):\n"
        "            if isinstance(b, str):\n"
        "                b = b.encode('latin-1')\n"
        "            return super().write(b)\n"
        "        def getvalue(self):\n"
        "            return super().getvalue().decode('latin-1')\n"
        "    _o4_pymsg.StringIO = _O4BytesIO\n"
        "    _orig_tag_bytes = getattr(_o4_pb_enc, 'TagBytes', None)\n"
        "    if _orig_tag_bytes is not None:\n"
        "        def _o4_tag_bytes(field_number, wire_type):\n"
        "            t = _orig_tag_bytes(field_number, wire_type)\n"
        "            return t.encode('latin-1') if isinstance(t, str) else t\n"
        "        _o4_pb_enc.TagBytes = _o4_tag_bytes\n"
        "    def _o4_varint_encoder():\n"
        "        def _enc(write, value):\n"
        "            bits = value & 0x7f\n"
        "            value >>= 7\n"
        "            while value:\n"
        "                write(bytes((0x80 | bits,)))\n"
        "                bits = value & 0x7f\n"
        "                value >>= 7\n"
        "            return write(bytes((bits,)))\n"
        "        return _enc\n"
        "    _o4_pb_enc._VarintEncoder = _o4_varint_encoder\n"
        "    _o4_pb_enc._EncodeVarint = _o4_varint_encoder()\n"
        "    def _o4_varint_bytes(value):\n"
        "        buf = bytearray()\n"
        "        bits = value & 0x7f\n"
        "        value >>= 7\n"
        "        while value:\n"
        "            buf.append(0x80 | bits)\n"
        "            bits = value & 0x7f\n"
        "            value >>= 7\n"
        "        buf.append(bits)\n"
        "        return bytes(buf)\n"
        "    _o4_pb_enc._VarintBytes = _o4_varint_bytes\n"
        "    # Allow direct composite field assignment via CopyFrom/ClearField (mirrors UI/org ops).\n"
        "    _orig_add_comp = _o4_pymsg._AddPropertiesForNonRepeatedCompositeField\n"
        "    def _o4_add_comp(field, cls):\n"
        "        _orig_add_comp(field, cls)\n"
        "        fname = field.name\n"
        "        prop = getattr(cls, fname, None)\n"
        "        if prop is not None:\n"
        "            fget = prop.fget\n"
        "            def _fset(self, val, _fn=fname, _fg=fget):\n"
        "                if val is None:\n"
        "                    self.ClearField(_fn)\n"
        "                elif hasattr(val, 'ByteSize'):\n"
        "                    _fg(self).CopyFrom(val)\n"
        "                else:\n"
        "                    _fg(self).CopyFrom(_fg(self))\n"
        "            setattr(cls, fname, property(fget, _fset, prop.fdel, prop.__doc__))\n"
        "    _o4_pymsg._AddPropertiesForNonRepeatedCompositeField = _o4_add_comp\n"
        "    # EA's custom protobuf fork adds .append(elem) on RepeatedCompositeFieldContainer.\n"
        "    from google.protobuf.internal.containers import RepeatedCompositeFieldContainer as _O4RCFC\n"
        "    if not hasattr(_O4RCFC, 'append'):\n"
        "        def _o4_rcfc_append(self, elem):\n"
        "            _item = self.add()\n"
        "            _item.CopyFrom(elem)\n"
        "            return _item\n"
        "        _O4RCFC.append = _o4_rcfc_append\n"
        "except Exception as _e:\n"
        "    print('[OpenTS4 PyBoot] protobuf bridge note:', _e)\n"
        "# Before XML tuning runs, LocalizationHelperTuning.RAW_TEXT is still an\n"
        "# unbound TunableLocalizedStringFactory descriptor; bind a minimal callable.\n"
        "try:\n"
        "    import sims4.localization as _o4_loc\n"
        "    if hasattr(_o4_loc, 'LocalizationHelperTuning') and not callable(getattr(_o4_loc.LocalizationHelperTuning, 'RAW_TEXT', None)):\n"
        "        def _o4_raw_text(text='', *a, **k):\n"
        "            return _o4_loc._create_localized_string(0x0A000000, text)\n"
        "        _o4_loc.LocalizationHelperTuning.RAW_TEXT = _o4_raw_text\n"
        "except Exception as _e:\n"
        "    print('[OpenTS4 PyBoot] loc init note:', _e)\n"
        "targets = [\n"
        "    'enum', 'paths', 'singletons', 'uid',\n"
        "    'sims4', 'sims4.hash_util', 'sims4.log', 'sims4.commands', 'sims4.resources',\n"
        "    'protocolbuffers.Consts_pb2', 'protocolbuffers.ResourceKey_pb2',\n"
        "    'protocolbuffers.DistributorOps_pb2', 'protocolbuffers.FileSerialization_pb2',\n"
        "    'services',\n"
        "    'clock', 'omega', 'persistence_error_types', 'distributor.system',\n"
        "    'game_services', 'server.client', 'sims.sim_info_manager',\n"
        "    'objects.object_manager', 'zone', 'zone_spin_up_service',\n"
        "]\n"
        "ok_count = 0\n"
        "fail_count = 0\n"
        "for name in targets:\n"
        "    try:\n"
        "        mod = importlib.import_module(name)\n"
        "        ok_count += 1\n"
        "        print('[OK]   ', name)\n"
        "    except Exception as exc:\n"
        "        fail_count += 1\n"
        "        print('[FAIL] ', name, '->', type(exc).__name__ + ':', exc)\n"
        "        if name == 'zone':\n"
        "            traceback.print_exc()\n"
        "print('[OpenTS4 PyBoot] Summary: %d OK, %d FAIL' % (ok_count, fail_count))\n";

    // Scan and register real .ts4script archives from <user-dir>/Mods when --mount-mods is enabled.
    if (mount_mods && !user_dir.empty()) {
        boot_code +=
            "import os as _o4_os, zipfile as _o4_zf\n"
            "_mods_root = r'''" + user_dir + "/Mods'''\n"
            "_ts4scripts = []\n"
            "for _dp, _dn, _fn in _o4_os.walk(_mods_root):\n"
            "    for _f in sorted(_fn):\n"
            "        if _f.lower().endswith('.ts4script'):\n"
            "            _ts4scripts.append(_o4_os.path.join(_dp, _f))\n"
            "for _sp in _ts4scripts:\n"
            "    if _sp not in sys.path:\n"
            "        sys.path.insert(0, _sp)\n"
            "print('[MODS] Discovered %d .ts4script archives on sys.path' % len(_ts4scripts))\n"
            "_mod_ok = 0\n"
            "_mod_fail = 0\n"
            "for _sp in _ts4scripts:\n"
            "    try:\n"
            "        with _o4_zf.ZipFile(_sp, 'r') as _zf:\n"
            "            _pyc_count = sum(1 for _m in _zf.namelist() if _m.endswith(('.pyc', '.pyo')))\n"
            "        _mod_ok += 1\n"
            "    except Exception as _me:\n"
            "        _mod_fail += 1\n"
            "        print('[MODS FAIL]', _sp, type(_me).__name__, _me)\n"
            "print('[MODS] Verified %d/%d .ts4script ZIP archives readable (%d failed)' % (_mod_ok, len(_ts4scripts), _mod_fail))\n"
            "# Attempt importing top-level entrypoints of each .ts4script (mirrors sims4.importer.utils).\n"
            "_imp_ok = 0\n"
            "_imp_fail = 0\n"
            "_err_buckets = {}\n"
            "for _sp in _ts4scripts:\n"
            "    try:\n"
            "        with _o4_zf.ZipFile(_sp, 'r') as _zf:\n"
            "            _names = [n for n in _zf.namelist() if n.endswith(('.pyc', '.pyo')) and '__init__' in n or (n.endswith(('.pyc', '.pyo')) and '/' not in n)]\n"
            "        if not _names:\n"
            "            continue\n"
            "        _entry = sorted(_names, key=lambda x: x.count('/'))[0]\n"
            "        _fqn = _entry[:-4].replace('/', '.')\n"
            "        if _fqn.endswith('.__init__'):\n"
            "            _fqn = _fqn[:-9]\n"
            "        try:\n"
            "            importlib.import_module(_fqn)\n"
            "            _imp_ok += 1\n"
            "            print('[MOD OK]   ', _o4_os.path.basename(_sp), '->', _fqn)\n"
            "        except Exception as _ie:\n"
            "            _imp_fail += 1\n"
            "            _ek = type(_ie).__name__ + ': ' + str(_ie)\n"
            "            _err_buckets[_ek] = _err_buckets.get(_ek, 0) + 1\n"
            "            print('[MOD FAIL] ', _o4_os.path.basename(_sp), '->', _fqn, '->', _ek)\n"
            "    except Exception:\n"
            "        pass\n"
            "print('[MODS] Entrypoint imports: %d OK, %d FAIL' % (_imp_ok, _imp_fail))\n"
            "for _k, _v in sorted(_err_buckets.items(), key=lambda kv: -kv[1])[:8]:\n"
            "    print('[MOD BLOCKER x%d] %s' % (_v, _k))\n";
    }

    // Decode the real SaveGameData protobuf using real Maxis FileSerialization_pb2.
    if (!save_pb_bytes.empty()) {
        if (!py.set_bytes_global("_opents4_save_pb", save_pb_bytes, error)) {
            std::cerr << "[OpenTS4 PyBoot] Failed injecting SaveGameData bytes: " << error << '\n';
        } else {
            boot_code +=
                "try:\n"
                "    from protocolbuffers import FileSerialization_pb2\n"
                "    pb = FileSerialization_pb2.SaveGameData()\n"
                "    rc = pb.ParseFromString(_opents4_save_pb)\n"
                "    print('[SAVE] raw_len=%d parse_rc=%r byte_size=%d' % (len(_opents4_save_pb), rc, pb.ByteSize()))\n"
                "    print('[SAVE] parsed_fields:', [(f.name, type(v).__name__) for f, v in pb.ListFields()][:12])\n"
                "    print('[SAVE] slot_id=0x%x name=%r' % (pb.save_slot.slot_id, pb.save_slot.slot_name))\n"
                "    print('[SAVE] active_household_id=%d' % (pb.save_slot.active_household_id,))\n"
                "    print('[SAVE] neighborhoods=%d households=%d sims=%d zones=%d' % (\n"
                "        len(pb.neighborhoods), len(pb.households), len(pb.sims), len(pb.zones)))\n"
                "    print('[SAVE] timestamp=%d account_id=%d' % (pb.save_slot.timestamp, pb.account.nucleus_id))\n"
                "    print('[SAVE] note: probing SaveSlotData / SaveGameData unknown_fields=%d' % len(getattr(pb, '_unknown_fields', ())))\n"
                "except Exception as exc:\n"
                "    print('[SAVE ERROR]', type(exc).__name__ + ':', exc)\n";
        }
    }

    // Optional: actually boot Maxis global services (services.start_global_services(0)).
    if (boot_services) {
        boot_code +=
            "try:\n"
            "    import services as _o4_svc\n"
            "    import sims4.tuning.merged_tuning_manager as _o4_mtm\n"
            "    import sims4.tuning.serialization as _o4_ser\n"
            "    import sims4.resources as _o4_res\n"
            "    import sims4.log as _o4_log\n"
            "    import time as _o4_time\n"
            "    _o4_err_count = 0\n"
            "    _orig_err = _o4_log.Logger.error\n"
            "    def _dbg_err(self, msg, *a, **k):\n"
            "        global _o4_err_count\n"
            "        _o4_err_count += 1\n"
            "        return _orig_err(self, msg, *a, **k)\n"
            "    _o4_log.Logger.error = _dbg_err\n"
            "    _o4_svc.start_global_services(0)\n"
            "    _mgrs = list(_o4_svc.tuning_managers.values())\n"
            "    print('[SERVICES OK] start_global_services(0) completed! tuning_managers=%d' % len(_mgrs))\n"
            "    # Load real combined binary tuning (0x62E94D38 DATA v0x0101) via clean-room _tuning.\n"
            "    _t0 = _o4_time.time()\n"
            "    _o4_mtm.clear_manager()\n"
            "    _o4_mtm.create_manager()\n"
            "    _mtm = _o4_mtm.get_manager()\n"
            "    _mtm.load()\n"
            "    print('[TUNING OK] Combined tuning loaded in %.2fs (indexed=%d, types=%d)' % (\n"
            "        _o4_time.time() - _t0, len(_mtm.indexed_tunables), len(_mtm._tuning_resources)))\n"
            "    # Pre-tuning guard for lazy module imports referencing untuned TunableBase defaults.\n"
            "    import sims4.tuning.tunable as _o4_tun\n"
            "    from sims4.tuning.tunable_base import TunableBase as _O4TB\n"
            "    _orig_tinit = _o4_tun.Tunable.__init__\n"
            "    def _o4_tinit(self, tunable_type, default=None, *a, **k):\n"
            "        if isinstance(default, _O4TB):\n"
            "            default = getattr(default, '_default', None)\n"
            "            if default is None:\n"
            "                default = 0.0 if tunable_type is float else (0 if tunable_type is int else None)\n"
            "        return _orig_tinit(self, tunable_type, default, *a, **k)\n"
            "    _o4_tun.Tunable.__init__ = _o4_tinit\n"
            "    # Phase 1: create all tuned class shells so cross-references resolve.\n"
            "    _t1 = _o4_time.time()\n"
            "    _total_cls = 0\n"
            "    for _tm in _mgrs:\n"
            "        _tm.create_class_instances()\n"
            "        _total_cls += len(_tm._tuned_classes)\n"
            "    print('[TUNING OK] create_class_instances: %d classes in %.2fs' % (_total_cls, _o4_time.time() - _t1))\n"
            "    # Install clean-room PropertyStreamReader/Writer & ObjectSlots before module tuning\n"
            "    # so DefinitionManager.get() parses real OBJD definitions (e.g. SimInfo.SIM_DEFINITIONS).\n"
            "    import sims4 as _o4_s4, struct as _o4_struct\n"
            "    _O4_PS_MISSING = object()\n"
            "    class _O4PropertyStreamReader:\n"
            "        def __init__(self, data=b''):\n"
            "            self._data = bytes(data) if isinstance(data, (bytes, bytearray, memoryview)) else b''\n"
            "            self._offsets = {}\n"
            "            if len(self._data) >= 6:\n"
            "                _ver, _toff = _o4_struct.unpack_from('<HI', self._data, 0)\n"
            "                if 6 <= _toff and _toff + 2 <= len(self._data):\n"
            "                    (_cnt,) = _o4_struct.unpack_from('<H', self._data, _toff)\n"
            "                    _end = _toff + 2 + _cnt * 8\n"
            "                    if _end <= len(self._data):\n"
            "                        for _i in range(_cnt):\n"
            "                            _k, _o = _o4_struct.unpack_from('<II', self._data, _toff + 2 + _i * 8)\n"
            "                            self._offsets[_k] = _o\n"
            "        _KEY_MAP = {\n"
            "            'Name': 0xe7f07786, 'Tuning': 0x790fa4bc, 'TuningId': 0xb994039b,\n"
            "            'Icon': 0xcaded888, 'Rig': 0xe206ae4f, 'Model': 0x8a85aff3,\n"
            "            'Slot': 0x8d20acc6, 'Footprint': 0x6c737ad8, 'Components': 0xe6e421fb,\n"
            "            'SimoleonPrice': 0xecd5a95f,\n"
            "        }\n"
            "        def _rkey(self, key):\n"
            "            if isinstance(key, str):\n"
            "                _m = self._KEY_MAP.get(key)\n"
            "                if _m is not None: return _m\n"
            "                import sims4.hash_util as _hu\n"
            "                return _hu.hash32(key)\n"
            "            return key\n"
            "        def _ret_missing(self, key, default):\n"
            "            if default is _O4_PS_MISSING: raise KeyError(key)\n"
            "            return default\n"
            "        def _rd_fmt(self, key, fmt, size, default):\n"
            "            _o = self._offsets.get(self._rkey(key))\n"
            "            if _o is None or _o + size > len(self._data): return self._ret_missing(key, default)\n"
            "            return _o4_struct.unpack_from(fmt, self._data, _o)[0]\n"
            "        def _rd_seq(self, key, code, size, default):\n"
            "            _o = self._offsets.get(self._rkey(key))\n"
            "            if _o is None or _o + 4 > len(self._data): return self._ret_missing(key, default)\n"
            "            (_n,) = _o4_struct.unpack_from('<I', self._data, _o)\n"
            "            if _o + 4 + _n * size > len(self._data): return self._ret_missing(key, default)\n"
            "            return tuple(_o4_struct.unpack_from('<' + str(_n) + code, self._data, _o + 4))\n"
            "        def read_uint8(self, key, default=_O4_PS_MISSING): return self._rd_fmt(key, '<B', 1, default)\n"
            "        def read_uint16(self, key, default=_O4_PS_MISSING): return self._rd_fmt(key, '<H', 2, default)\n"
            "        def read_uint32(self, key, default=_O4_PS_MISSING): return self._rd_fmt(key, '<I', 4, default)\n"
            "        def read_uint64(self, key, default=_O4_PS_MISSING): return self._rd_fmt(key, '<Q', 8, default)\n"
            "        def read_int8(self, key, default=_O4_PS_MISSING): return self._rd_fmt(key, '<b', 1, default)\n"
            "        def read_int16(self, key, default=_O4_PS_MISSING): return self._rd_fmt(key, '<h', 2, default)\n"
            "        def read_int32(self, key, default=_O4_PS_MISSING): return self._rd_fmt(key, '<i', 4, default)\n"
            "        def read_int64(self, key, default=_O4_PS_MISSING): return self._rd_fmt(key, '<q', 8, default)\n"
            "        def read_float(self, key, default=_O4_PS_MISSING): return self._rd_fmt(key, '<f', 4, default)\n"
            "        def read_bool(self, key, default=_O4_PS_MISSING): return self._rd_fmt(key, '<?', 1, default)\n"
            "        def read_string8(self, key, default=_O4_PS_MISSING):\n"
            "            _o = self._offsets.get(self._rkey(key))\n"
            "            if _o is None or _o + 4 > len(self._data): return self._ret_missing(key, default)\n"
            "            (_n,) = _o4_struct.unpack_from('<I', self._data, _o)\n"
            "            if _o + 4 + _n > len(self._data): return self._ret_missing(key, default)\n"
            "            return self._data[_o + 4:_o + 4 + _n].decode('utf-8', 'replace')\n"
            "        def read_string16(self, key, default=_O4_PS_MISSING):\n"
            "            _o = self._offsets.get(self._rkey(key))\n"
            "            if _o is None or _o + 4 > len(self._data): return self._ret_missing(key, default)\n"
            "            (_n,) = _o4_struct.unpack_from('<I', self._data, _o)\n"
            "            if _o + 4 + _n * 2 > len(self._data): return self._ret_missing(key, default)\n"
            "            return self._data[_o + 4:_o + 4 + _n * 2].decode('utf-16-le', 'replace')\n"
            "        def read_bytes(self, key, default=_O4_PS_MISSING):\n"
            "            _o = self._offsets.get(self._rkey(key))\n"
            "            if _o is None or _o + 4 > len(self._data): return self._ret_missing(key, default)\n"
            "            (_n,) = _o4_struct.unpack_from('<I', self._data, _o)\n"
            "            if _o + 4 + _n > len(self._data): return self._ret_missing(key, default)\n"
            "            return self._data[_o + 4:_o + 4 + _n]\n"
            "        def read_uint16s(self, key, default=_O4_PS_MISSING): return self._rd_seq(key, 'H', 2, default)\n"
            "        def read_uint32s(self, key, default=_O4_PS_MISSING): return self._rd_seq(key, 'I', 4, default)\n"
            "        def read_uint64s(self, key, default=_O4_PS_MISSING): return self._rd_seq(key, 'Q', 8, default)\n"
            "        def read_floats(self, key, default=_O4_PS_MISSING): return self._rd_seq(key, 'f', 4, default)\n"
            "        def read_int32s(self, key, default=_O4_PS_MISSING): return self._rd_seq(key, 'i', 4, default)\n"
            "        def read_int64s(self, key, default=_O4_PS_MISSING): return self._rd_seq(key, 'q', 8, default)\n"
            "        def read_bools(self, key, default=_O4_PS_MISSING): return self._rd_seq(key, '?', 1, default)\n"
            "        def create_child(self, key):\n"
            "            _b = self.read_bytes(key, None)\n"
            "            return _O4PropertyStreamReader(_b) if _b is not None else _O4PropertyStreamReader()\n"
            "        def uint8(self, key): return self.read_uint8(key)\n"
            "        def uint16(self, key): return self.read_uint16(key)\n"
            "        def uint32(self, key): return self.read_uint32(key)\n"
            "        def uint64(self, key): return self.read_uint64(key)\n"
            "        def int8(self, key): return self.read_int8(key)\n"
            "        def int16(self, key): return self.read_int16(key)\n"
            "        def int32(self, key): return self.read_int32(key)\n"
            "        def int64(self, key): return self.read_int64(key)\n"
            "        def float(self, key): return self.read_float(key)\n"
            "        def bool(self, key): return self.read_bool(key)\n"
            "        def string8(self, key): return self.read_string8(key)\n"
            "        def string16(self, key): return self.read_string16(key)\n"
            "        def bytes(self, key): return self.read_bytes(key)\n"
            "        def uint16s(self, key): return self.read_uint16s(key)\n"
            "        def uint32s(self, key): return self.read_uint32s(key)\n"
            "        def uint64s(self, key): return self.read_uint64s(key)\n"
            "        def int32s(self, key): return self.read_int32s(key)\n"
            "        def int64s(self, key): return self.read_int64s(key)\n"
            "        def floats(self, key): return self.read_floats(key)\n"
            "        def bools(self, key): return self.read_bools(key)\n"
            "        def resourceKeys(self, key):\n"
            "            _o = self._offsets.get(self._rkey(key))\n"
            "            if _o is None or _o + 4 > len(self._data): raise KeyError(key)\n"
            "            (_n,) = _o4_struct.unpack_from('<I', self._data, _o)\n"
            "            if _o + 4 + _n * 16 > len(self._data): raise KeyError(key)\n"
            "            _out = []\n"
            "            for _i in range(_n):\n"
            "                _inst, _typ, _grp = _o4_struct.unpack_from('<QII', self._data, _o + 4 + _i * 16)\n"
            "                _out.append(_o4_res.Key(_typ, _inst, _grp))\n"
            "            return _out\n"
            "        def resourceKey(self, key):\n"
            "            _ks = self.resourceKeys(key)\n"
            "            if not _ks: raise KeyError(key)\n"
            "            return _ks[0]\n"
            "        def get_key_list(self): return list(self._offsets.keys())\n"
            "    class _O4PropertyStreamWriter:\n"
            "        def __init__(self): self._props = {}\n"
            "        def write_uint8(self, key, val): self._props[key] = val\n"
            "        def write_uint16(self, key, val): self._props[key] = val\n"
            "        def write_uint32(self, key, val): self._props[key] = val\n"
            "        def write_uint64(self, key, val): self._props[key] = val\n"
            "        def write_int8(self, key, val): self._props[key] = val\n"
            "        def write_int16(self, key, val): self._props[key] = val\n"
            "        def write_int32(self, key, val): self._props[key] = val\n"
            "        def write_int64(self, key, val): self._props[key] = val\n"
            "        def write_float(self, key, val): self._props[key] = val\n"
            "        def write_bool(self, key, val): self._props[key] = val\n"
            "        def write_string8(self, key, val): self._props[key] = val\n"
            "        def write_string16(self, key, val): self._props[key] = val\n"
            "        def write_bytes(self, key, val): self._props[key] = val\n"
            "        def write_uint32s(self, key, val): self._props[key] = val\n"
            "        def write_uint64s(self, key, val): self._props[key] = val\n"
            "        def write_floats(self, key, val): self._props[key] = val\n"
            "        def write_int32s(self, key, val): self._props[key] = val\n"
            "        def write_int64s(self, key, val): self._props[key] = val\n"
            "        def write_bools(self, key, val): self._props[key] = val\n"
            "        def open(self): return b''\n"
            "        def close(self): return b''\n"
            "        def create_child(self, key): return _O4PropertyStreamWriter()\n"
            "        def commit_child(self, key, child): self._props[key] = child._props\n"
            "    if getattr(_o4_s4, 'PropertyStreamReader', None) is None:\n"
            "        _o4_s4.PropertyStreamReader = _O4PropertyStreamReader\n"
            "    if getattr(_o4_s4, 'PropertyStreamWriter', None) is None:\n"
            "        _o4_s4.PropertyStreamWriter = _O4PropertyStreamWriter\n"
            "    class _O4ObjectSlots:\n"
            "        def __init__(self, key=None):\n"
            "            self.key = key\n"
            "            self.slots = []\n"
            "        def get_runtime_slots_gen(self, *a, **k): return iter(())\n"
            "        def get_containment_slots_gen(self, *a, **k): return iter(())\n"
            "        def get_bone_names(self, *a, **k): return ()\n"
            "        def get_slot_types_for_bone(self, *a, **k): return ()\n"
            "    if getattr(_o4_s4, 'ObjectSlots', None) is None:\n"
            "        _o4_s4.ObjectSlots = _O4ObjectSlots\n"
            "    # Phase 2: load module tuning (<M>) resources in 2 passes so dynamic enums\n"
            "    # (tag, DeathType, etc.) resolve before dependent modules like aging_tuning.\n"
            "    _t2 = _o4_time.time()\n"
            "    _tun_items = sorted(\n"
            "        _mtm._tuning_resources.get('tun', {}).items(),\n"
            "        key=lambda kv: (0 if kv[1].get('n') == 'tag' else (1 if 'enums' in str(kv[1].get('n', '')) else 2), str(kv[1].get('n', ''))))\n"
            "    _mod_ok = 0\n"
            "    _retry_items = []\n"
            "    for _res_id, _elem in _tun_items:\n"
            "        _mname = _elem.get('n')\n"
            "        if not _mname:\n"
            "            continue\n"
            "        try:\n"
            "            _mod = importlib.import_module(_mname)\n"
            "            _o4_ser.load_module_tuning(_mod, _o4_res.Key(_o4_res.Types.TUNING, int(_res_id), 0))\n"
            "            _mod_ok += 1\n"
            "        except Exception:\n"
            "            _retry_items.append((_res_id, _elem))\n"
            "    _mod_fail = 0\n"
            "    for _res_id, _elem in _retry_items:\n"
            "        _mname = _elem.get('n')\n"
            "        try:\n"
            "            _mod = importlib.import_module(_mname)\n"
            "            _o4_ser.load_module_tuning(_mod, _o4_res.Key(_o4_res.Types.TUNING, int(_res_id), 0))\n"
            "            _mod_ok += 1\n"
            "        except Exception:\n"
            "            _mod_fail += 1\n"
            "    print('[TUNING OK] load_module_tuning: %d ok, %d skipped/failed in %.2fs' % (_mod_ok, _mod_fail, _o4_time.time() - _t2))\n"
            "    # Phase 3: populate all 117 instance tuning managers.\n"
            "    _t3 = _o4_time.time()\n"
            "    _tm_ok = 0\n"
            "    _tm_fail = 0\n"
            "    for _tm in _mgrs:\n"
            "        try:\n"
            "            _tm.load_data_into_class_instances()\n"
            "            _tm_ok += 1\n"
            "        except Exception:\n"
            "            _tm_fail += 1\n"
            "    print('[TUNING OK] load_data_into_class_instances: %d ok, %d fail in %.2fs' % (_tm_ok, _tm_fail, _o4_time.time() - _t3))\n"
            "    # Phase 4: drain registered tuning callbacks across all 117 managers (e.g. Venue.sub_venue_types).\n"
            "    _t4 = _o4_time.time()\n"
            "    _cb_ok = 0\n"
            "    _cb_fail = 0\n"
            "    for _tm in _mgrs:\n"
            "        try:\n"
            "            for _ in _tm.invoke_registered_callbacks_gen():\n"
            "                pass\n"
            "            _cb_ok += 1\n"
            "        except Exception:\n"
            "            _cb_fail += 1\n"
            "    print('[TUNING OK] invoke_registered_callbacks_gen: %d ok, %d fail in %.2fs' % (_cb_ok, _cb_fail, _o4_time.time() - _t4))\n"
            "    # Activate a real Distributor instance so services & relationships can queue ops onto _omega.\n"
            "    import distributor.system as _o4_dist\n"
            "    if _o4_dist.Distributor.instance() is None:\n"
            "        _o4_dist._distributor_instance = _o4_dist.Distributor()\n"
            "    # Start real Maxis game_services & Zone!\n"
            "    from protocolbuffers import FileSerialization_pb2 as _o4_fs\n"
            "    import game_services as _o4_gs\n"
            "    _o4_save_pb = globals().get('pb')\n"
            "    if _o4_save_pb is not None and len(_o4_save_pb.zones) > 0:\n"
            "        _slot_pb = _o4_save_pb.save_slot\n"
            "        _active_hh_id = _slot_pb.active_household_id\n"
            "        _active_hh = next((h for h in _o4_save_pb.households if h.household_id == _active_hh_id), None)\n"
            "        _zone_id = _active_hh.home_zone if (_active_hh and _active_hh.home_zone) else _o4_save_pb.zones[0].zone_id\n"
            "        _zone_pb = next((zp for zp in _o4_save_pb.zones if zp.zone_id == _zone_id), _o4_save_pb.zones[0])\n"
            "        _o4_gs.start_services(_slot_pb)\n"
            "        print('[GAME SERVICES OK] game_services.start_services completed! event_mgr=%r' % getattr(_o4_gs.service_manager, 'event_manager_service', None))\n"
            "        _ps = _o4_svc.get_persistence_service()\n"
            "        _ps._save_game_data_proto = _o4_save_pb\n"
            "        _ps.clear_zone_data_pb_cache()\n"
            "        _ps._zone_data_pb_cache = {zp.zone_id: zp for zp in _o4_save_pb.zones}\n"
            "        _zm = _o4_svc.get_zone_manager()\n"
            "        _z = _zm.create_zone(_zone_id, _zone_pb, _slot_pb)\n"
            "        print('[ZONE OK] Real save Zone created: id=0x%x hh=%r world=%d lot=%d' % (\n"
            "            _z.id, getattr(_active_hh, 'name', None), _zone_pb.world_id, _zone_pb.lot_id))\n"
            "        _z.start_services(_zone_pb, _slot_pb)\n"
            "        _zm._update_current_zone(_z.id)\n"
            "        print('[ZONE OK] Zone.start_services completed! state=%r' % getattr(_z, '_zone_state', None))\n"
            "        # Wire real Account + Client + active venue + navmesh spin-up state and boot the lot!\n"
            "        import _buildbuy as _o4_bb, zone_types as _o4_zt\n"
            "        from server.account import Account as _O4Acct\n"
            "        _vm = _o4_svc.get_instance_manager(_o4_res.Types.VENUE)\n"
            "        _vr = next((c for c in _vm._tuned_classes.values() if getattr(c, '__name__', '') == 'venue_residential'), None)\n"
            "        _vr_id = getattr(_vr, 'guid64', 0) if _vr else 0\n"
            "        if _vr_id:\n"
            "            _o4_bb.get_current_venue = lambda *a, **k: _vr_id\n"
            "        _acct_svc = _o4_svc.account_service()\n"
            "        _acct = _O4Acct(_o4_save_pb.account.nucleus_id or 1, _o4_save_pb.account.persona_name or 'OpenTS4Player')\n"
            "        _acct_svc.add_account(_acct)\n"
            "        _active_sim_id = _active_hh.sims.ids[0] if (_active_hh and len(_active_hh.sims.ids) > 0) else 0\n"
            "        _client = _o4_svc.client_manager().create_client(1, _acct, _active_hh_id)\n"
            "        _z.load_zone()\n"
            "        _vs = _o4_svc.venue_service()\n"
            "        if _o4_svc.get_current_venue() is None and _vr is not None:\n"
            "            _vs._active_venue = _vr()\n"
            "        print('[ZONE OK] Zone.load_zone() completed! state=%r venue=%r' % (_z._zone_state, _o4_svc.get_current_venue()))\n"
            "        _z._set_zone_state(_o4_zt.ZoneState.OBJECTS_LOADED)\n"
            "        _z.on_client_connect(_client)\n"
            "        _sm = _o4_svc.sim_info_manager()\n"
            "        if getattr(_sm, '_sim_info_to_spin_up_action', None) is None:\n"
            "            _sm._sim_info_to_spin_up_action = {}\n"
            "        import gsi_handlers as _o4_gsi, pkgutil as _o4_pu\n"
            "        for _mi in _o4_pu.iter_modules(_o4_gsi.__path__):\n"
            "            try: importlib.import_module('gsi_handlers.' + _mi.name)\n"
            "            except Exception: pass\n"
            "        _spin_ok = _z.do_zone_spin_up(_active_hh_id, _active_sim_id)\n"
            "        print('[ZONE SPINUP] do_zone_spin_up -> %r state=%r households=%d sim_infos=%d' % (\n"
            "            _spin_ok, _z._zone_state, len(_o4_svc.household_manager()), len(_sm)))\n"
            "        # Advance the ZoneSpinUpService state machine past _HittingTheirMarksState into ZoneState.RUNNING.\n"
            "        _sus = getattr(_z, 'zone_spin_up_service', None)\n"
            "        if _spin_ok and _sus is not None:\n"
            "            for _tk in range(40):\n"
            "                _sus.update()\n"
            "                if _z._zone_state == _o4_zt.ZoneState.RUNNING:\n"
            "                    break\n"
            "            _ah = _o4_svc.active_household()\n"
            "            print('[ZONE RUNNING] state=%r is_zone_running=%r ticks=%d active_hh_sims=%d sim_infos=%d' % (\n"
            "                _z._zone_state, _z.is_zone_running, _tk + 1, len(_ah) if _ah else 0, len(_sm)))\n"
            "    else:\n"
            "        _slot_pb = _o4_fs.SaveSlotData()\n"
            "        _zone_pb = _o4_fs.ZoneData()\n"
            "        _o4_gs.start_services(_slot_pb)\n"
            "        print('[GAME SERVICES OK] game_services.start_services completed! event_mgr=%r' % getattr(_o4_gs.service_manager, 'event_manager_service', None))\n"
            "        _zm = _o4_svc.get_zone_manager()\n"
            "        _z = _zm.create_zone(1, _zone_pb, _slot_pb)\n"
            "        print('[ZONE OK] ZoneManager.create_zone ->', type(_z).__name__, 'id=%r' % getattr(_z, 'id', None))\n"
            "        _z.start_services(_zone_pb, _slot_pb)\n"
            "        _zm._update_current_zone(_z.id)\n"
            "        print('[ZONE OK] Zone.start_services completed! state=%r' % getattr(_z, '_zone_state', None))\n"
            "except Exception as _se:\n"
            "    print('[SERVICES/ZONE FAIL]', type(_se).__name__ + ':', _se)\n"
            "    traceback.print_exc()\n";
    }

    if (!py.run_string(boot_code, error)) {
        std::cerr << "Boot script failed: " << error << '\n';
        return 3;
    }

    if (!exec_file.empty()) {
        std::ifstream ifs(exec_file);
        if (!ifs) {
            std::cerr << "[OpenTS4 PyBoot] Cannot open --exec-file: " << exec_file << '\n';
            return 4;
        }
        std::ostringstream ss;
        ss << ifs.rdbuf();
        if (!py.run_string(ss.str(), error)) {
            std::cerr << "[OpenTS4 PyBoot] --exec-file failed: " << error << '\n';
            return 4;
        }
    }

    // Decode real placed furniture from ZoneObjectData (0x00000006) in C++ via ProtoReader,
    // matching the exact active household home_zone ID (with largest-lot fallback).
    std::string lot_objs_py = "_o4_lot_objs = []\n_o4_lot_cx, _o4_lot_cz = 6.0, 6.0\n";
    if (!save_path.empty()) {
        opents4::assets::DbpfPackage zpkg;
        std::string zerr;
        if (zpkg.open(save_path, zerr)) {
            uint64_t target_zone_id = 0;
            // Read active household's home_zone from SaveGameData already parsed in C++.
            if (!save_pb_bytes.empty()) {
                opents4::protocol::ProtoReader pr(save_pb_bytes);
                opents4::protocol::ProtoField pf;
                std::string perr;
                uint64_t active_hh_id = 0;
                while (pr.read_next(pf, perr)) {
                    if (pf.field_number == 2) {
                        opents4::protocol::ProtoReader sr(pf.bytes);
                        opents4::protocol::ProtoField sf;
                        while (sr.read_next(sf, perr)) {
                            if (sf.field_number == 11) active_hh_id = sf.varint_value;
                        }
                    } else if (pf.field_number == 5 && active_hh_id != 0 && target_zone_id == 0) {
                        opents4::protocol::ProtoReader hr(pf.bytes);
                        opents4::protocol::ProtoField hf;
                        uint64_t hid = 0, hz = 0;
                        while (hr.read_next(hf, perr)) {
                            if (hf.field_number == 2) hid = hf.fixed64_value ? hf.fixed64_value : hf.varint_value;
                            else if (hf.field_number == 4) hz = hf.fixed64_value ? hf.fixed64_value : hf.varint_value;
                        }
                        if (hid == active_hh_id && hz != 0) target_zone_id = hz;
                    }
                }
            }

            const opents4::assets::DbpfEntry* exact_entry = nullptr;
            const opents4::assets::DbpfEntry* largest_entry = nullptr;
            for (const auto& e : zpkg.entries()) {
                if (e.key.type != 0x00000006u) continue;
                if (target_zone_id != 0 && e.key.instance == target_zone_id) {
                    exact_entry = &e;
                    break;
                }
                if (!largest_entry || e.mem_size > largest_entry->mem_size) {
                    largest_entry = &e;
                }
            }
            const opents4::assets::DbpfEntry* best_entry = exact_entry ? exact_entry : largest_entry;
            if (best_entry) {
                std::vector<uint8_t> zraw;
                if (zpkg.read_entry(*best_entry, zraw, zerr) && !zraw.empty()) {
                    std::ostringstream py_list;
                    py_list << "_o4_lot_objs = [";
                    size_t obj_count = 0;
                    double sum_x = 0.0, sum_z = 0.0;
                    auto f32 = [](uint32_t bits) noexcept -> float {
                        float v = 0.0f;
                        std::memcpy(&v, &bits, sizeof(v));
                        return v;
                    };
                    opents4::protocol::ProtoReader zr(zraw);
                    opents4::protocol::ProtoField zf;
                    std::string perr;
                    while (zr.read_next(zf, perr)) {
                        if (zf.field_number != 3) continue; // ZoneObjectData.objects (ObjectList)
                        opents4::protocol::ProtoReader lr(zf.bytes);
                        opents4::protocol::ProtoField lf;
                        while (lr.read_next(lf, perr)) {
                            if (lf.field_number != 1) continue; // ObjectList.objects (ObjectData)
                            uint64_t oid = 0, oguid = 0;
                            uint32_t mat_var = 0, geo_state = 0;
                            int level = 0;
                            float scale = 1.0f, px = 0.0f, py_pos = 0.0f, pz = 0.0f;
                            float qx = 0.0f, qy = 0.0f, qz = 0.0f, qw = 1.0f;
                            bool has_pos = false;
                            opents4::protocol::ProtoReader ordr(lf.bytes);
                            opents4::protocol::ProtoField of;
                            while (ordr.read_next(of, perr)) {
                                if (of.field_number == 1) oid = of.varint_value;
                                else if (of.field_number == 9) level = static_cast<int>(static_cast<int64_t>(of.varint_value));
                                else if (of.field_number == 10) scale = f32(of.fixed32_value);
                                else if (of.field_number == 21) mat_var = static_cast<uint32_t>(of.varint_value);
                                else if (of.field_number == 25) geo_state = static_cast<uint32_t>(of.varint_value);
                                else if (of.field_number == 30) oguid = of.varint_value;
                                else if (of.field_number == 5) {
                                    // ObjectData.position (Transform: field 1 = Vector3 translation, field 2 = Quaternion orientation).
                                    opents4::protocol::ProtoReader tr(of.bytes);
                                    opents4::protocol::ProtoField tf;
                                    while (tr.read_next(tf, perr)) {
                                        if (tf.field_number == 1 && !tf.bytes.empty()) {
                                            opents4::protocol::ProtoReader vr(tf.bytes);
                                            opents4::protocol::ProtoField vf;
                                            while (vr.read_next(vf, perr)) {
                                                if (vf.field_number == 1) { px = f32(vf.fixed32_value); has_pos = true; }
                                                else if (vf.field_number == 2) py_pos = f32(vf.fixed32_value);
                                                else if (vf.field_number == 3) pz = f32(vf.fixed32_value);
                                            }
                                        } else if (tf.field_number == 2 && !tf.bytes.empty()) {
                                            opents4::protocol::ProtoReader qr(tf.bytes);
                                            opents4::protocol::ProtoField qf;
                                            while (qr.read_next(qf, perr)) {
                                                if (qf.field_number == 1) qx = f32(qf.fixed32_value);
                                                else if (qf.field_number == 2) qy = f32(qf.fixed32_value);
                                                else if (qf.field_number == 3) qz = f32(qf.fixed32_value);
                                                else if (qf.field_number == 4) qw = f32(qf.fixed32_value);
                                            }
                                        } else if (tf.field_number == 1 && tf.wire_type == opents4::protocol::WireType::Fixed32) {
                                            px = f32(tf.fixed32_value); has_pos = true;
                                        } else if (tf.field_number == 2 && tf.wire_type == opents4::protocol::WireType::Fixed32) {
                                            py_pos = f32(tf.fixed32_value);
                                        } else if (tf.field_number == 3 && tf.wire_type == opents4::protocol::WireType::Fixed32) {
                                            pz = f32(tf.fixed32_value);
                                        } else if (tf.field_number == 4 && tf.wire_type == opents4::protocol::WireType::Fixed32) {
                                            qx = f32(tf.fixed32_value);
                                        } else if (tf.field_number == 5 && tf.wire_type == opents4::protocol::WireType::Fixed32) {
                                            qy = f32(tf.fixed32_value);
                                        } else if (tf.field_number == 6 && tf.wire_type == opents4::protocol::WireType::Fixed32) {
                                            qz = f32(tf.fixed32_value);
                                        } else if (tf.field_number == 7 && tf.wire_type == opents4::protocol::WireType::Fixed32) {
                                            qw = f32(tf.fixed32_value);
                                        }
                                    }
                                }
                            }
                            if (has_pos && px > -500.0f && px < 2000.0f && pz > -500.0f && pz < 2000.0f) {
                                if (obj_count > 0) py_list << ',';
                                py_list << '(' << oid << ',' << oguid << ','
                                        << px << ',' << py_pos << ',' << pz << ','
                                        << level << ',' << (scale > 0.0f ? scale : 1.0f) << ','
                                        << qx << ',' << qy << ',' << qz << ',' << qw << ','
                                        << mat_var << ',' << geo_state << ')';
                                sum_x += px;
                                sum_z += pz;
                                ++obj_count;
                                if (obj_count >= 800) break;
                            }
                        }
                        if (obj_count >= 800) break;
                    }
                    py_list << "]\n";
                    if (obj_count > 0) {
                        py_list << "_o4_lot_cx = " << (sum_x / static_cast<double>(obj_count)) << "\n";
                        py_list << "_o4_lot_cz = " << (sum_z / static_cast<double>(obj_count)) << "\n";
                    } else {
                        py_list << "_o4_lot_cx, _o4_lot_cz = 6.0, 6.0\n";
                    }
                    lot_objs_py = py_list.str();
                    std::cout << "[OpenTS4 PyBoot] Decoded ZoneObjectData (0x00000006): inst=0x"
                              << std::hex << best_entry->key.instance << std::dec
                              << (exact_entry ? " [exact home_zone]" : " [largest fallback]")
                              << " bytes=" << zraw.size()
                              << " objects=" << obj_count << '\n';
                }
            }
        }
    }

    if (serve_port > 0) {
        std::string serve_code =
            "import math as _o4_math, socket as _o4_sock, time as _o4_t, services as _o4_s\n"
            + lot_objs_py +
            "print('[LIVE SERVER] Streaming %d real placed objects on lot (center=%.1f, %.1f)' % (len(_o4_lot_objs), _o4_lot_cx, _o4_lot_cz), flush=True)\n"
            "_srv = _o4_sock.socket(_o4_sock.AF_INET, _o4_sock.SOCK_STREAM)\n"
            "_srv.setsockopt(_o4_sock.SOL_SOCKET, _o4_sock.SO_REUSEADDR, 1)\n"
            "_srv.bind(('127.0.0.1', " + std::to_string(serve_port) + "))\n"
            "_srv.listen(1)\n"
            "print('[LIVE SERVER] Listening for opents4_viewer on 127.0.0.1:" + std::to_string(serve_port) + "', flush=True)\n"
            "while True:\n"
            "    _conn, _addr = _srv.accept()\n"
            "    print('[LIVE SERVER] Viewer connected from', _addr, flush=True)\n"
            "    _conn.setblocking(False)\n"
            "    _cmd_buf = ''\n"
            "    _o4_clock_speed = 1\n"
            "    _o4_sim_t = 0.0\n"
            "    _o4_sim_pos = {}\n"
            "    _o4_sim_target = {}\n"
            "    _o4_last_t = _o4_t.time()\n"
            "    try:\n"
            "        while True:\n"
            "            try:\n"
            "                _chunk = _conn.recv(4096)\n"
            "                if _chunk == b'':\n"
            "                    break\n"
            "                _cmd_buf += _chunk.decode('utf-8', 'ignore')\n"
            "                while '\\n' in _cmd_buf:\n"
            "                    _cmdline, _cmd_buf = _cmd_buf.split('\\n', 1)\n"
            "                    _parts = _cmdline.strip().split('\\t')\n"
            "                    if _parts and _parts[0] == 'SPEED' and len(_parts) >= 2:\n"
            "                        try:\n"
            "                            _o4_clock_speed = max(0, min(3, int(_parts[1])))\n"
            "                            print('[LIVE CMD] clock_speed ->', _o4_clock_speed, flush=True)\n"
            "                        except ValueError: pass\n"
            "                    elif _parts and _parts[0] == 'SELECT_SIM' and len(_parts) >= 2:\n"
            "                        print('[LIVE CMD] select_sim ->', _parts[1], flush=True)\n"
            "                    elif _parts and _parts[0] == 'MOVE_TO' and len(_parts) >= 4:\n"
            "                        try:\n"
            "                            _sid = int(_parts[1])\n"
            "                            _tx, _tz = float(_parts[2]), float(_parts[3])\n"
            "                            _o4_sim_target[_sid] = (_tx, _tz)\n"
            "                            print('[LIVE CMD] move_to ->', _sid, _tx, _tz, flush=True)\n"
            "                        except ValueError: pass\n"
            "            except BlockingIOError:\n"
            "                pass\n"
            "            _now_t = _o4_t.time()\n"
            "            _dt = min(0.5, _now_t - _o4_last_t)\n"
            "            _o4_last_t = _now_t\n"
            "            _speed_mul = (0.0, 1.0, 2.0, 4.0)[_o4_clock_speed]\n"
            "            _sim_dt = _dt * _speed_mul\n"
            "            _o4_sim_t += _sim_dt\n"
            "            if _sim_dt > 0.0:\n"
            "                try:\n"
            "                    _ts = _o4_s.time_service()\n"
            "                    if _ts is not None and hasattr(_ts, 'update'): _ts.update()\n"
            "                except Exception: pass\n"
            "            _z = _o4_s.current_zone()\n"
            "            try:\n"
            "                _hh = _o4_s.active_household()\n"
            "                _sm = _o4_s.sim_info_manager()\n"
            "                _hm = _o4_s.household_manager()\n"
            "            except Exception:\n"
            "                _hh = None\n"
            "                _sm = None\n"
            "                _hm = None\n"
            "            _zs = getattr(_z, '_zone_state', None)\n"
            "            _zs_name = getattr(_zs, 'name', 'OBJECTS_ONLY' if _z is None else str(_zs))\n"
            "            _zid = getattr(_z, 'id', 0) if _z else 0\n"
            "            _hh_name = str(getattr(_hh, 'name', '')) if _hh else ''\n"
            "            _lines = ['STATE\\t%s\\t%x\\t%s\\t%d\\t%d\\t%d\\t%d\\t%d' % (\n"
            "                _zs_name, _zid, _hh_name.replace('\\t', ' '),\n"
            "                len(_hm) if _hm else 0, len(_sm) if _sm else 0,\n"
            "                getattr(_z, 'world_id', 0) if _z else 0,\n"
            "                getattr(_z, 'lot_id', 0) if _z else 0, _o4_clock_speed)]\n"
            "            _funds = 0\n"
            "            try:\n"
            "                if _hh is not None and hasattr(_hh, 'funds'):\n"
            "                    _funds = int(_hh.funds.money)\n"
            "            except Exception: pass\n"
            "            _lines.append('FUNDS\\t%d' % _funds)\n"
            "            _mins = int((21 * 60 + 25) + _o4_sim_t * 2.0)\n"
            "            _days = ('Sun','Mon','Tue','Wed','Thu','Fri','Sat')\n"
            "            _d_idx = (2 + (_mins // 1440)) % 7\n"
            "            _h24 = (_mins // 60) % 24\n"
            "            _mm = _mins % 60\n"
            "            _ampm = 'AM' if _h24 < 12 else 'PM'\n"
            "            _h12 = _h24 % 12 or 12\n"
            "            _lines.append('CLOCK\\t%s, %d:%02d %s' % (_days[_d_idx], _h12, _mm, _ampm))\n"
            "            for _oid, _oguid, _ox, _oy, _oz, _olv, _osc, _qx, _qy, _qz, _qw, _mv, _gs in _o4_lot_objs[:800]:\n"
            "                _lines.append('OBJ\\t%d\\t%d\\t%.3f\\t%.3f\\t%.3f\\t%d\\t%.2f\\t%.4f\\t%.4f\\t%.4f\\t%.4f\\t%d\\t%d' % (\n"
            "                    _oid, _oguid, _ox, _oy, _oz, _olv, _osc, _qx, _qy, _qz, _qw, _mv, _gs))\n"
            "            if _hh is not None:\n"
            "                _sims = list(_hh)\n"
            "                _cnt = max(1, len(_sims))\n"
            "                for _i, _si in enumerate(_sims):\n"
            "                    _sid = int(_si.id)\n"
            "                    if _sid not in _o4_sim_pos:\n"
            "                        _ix, _iy, _iz = _o4_lot_cx + ((_i % 4) - 1.5) * 1.4, 0.0, _o4_lot_cz + ((_i // 4) - 0.5) * 1.4\n"
            "                        try:\n"
            "                            _inst = _si.get_sim_instance() if hasattr(_si, 'get_sim_instance') else None\n"
            "                            if _inst is not None and getattr(_inst, 'position', None) is not None:\n"
            "                                _p = _inst.position\n"
            "                                _ix, _iy, _iz = float(_p.x), float(_p.y), float(_p.z)\n"
            "                        except Exception: pass\n"
            "                        _o4_sim_pos[_sid] = [_ix, _iy, _iz]\n"
            "                    _cur = _o4_sim_pos[_sid]\n"
            "                    # Prefer live Maxis Sim instance position when spawned; otherwise steer toward MOVE_TO target.\n"
            "                    _used_live = False\n"
            "                    try:\n"
            "                        _inst = _si.get_sim_instance() if hasattr(_si, 'get_sim_instance') else None\n"
            "                        if _inst is not None and getattr(_inst, 'position', None) is not None:\n"
            "                            _p = _inst.position\n"
            "                            _cur[0], _cur[1], _cur[2] = float(_p.x), float(_p.y), float(_p.z)\n"
            "                            _used_live = True\n"
            "                    except Exception: pass\n"
            "                    if not _used_live and _sid in _o4_sim_target and _sim_dt > 0.0:\n"
            "                        _tx, _tz = _o4_sim_target[_sid]\n"
            "                        _dx, _dz = _tx - _cur[0], _tz - _cur[2]\n"
            "                        _dist = _o4_math.hypot(_dx, _dz)\n"
            "                        _step = 1.6 * _sim_dt\n"
            "                        if _dist <= _step:\n"
            "                            _cur[0], _cur[2] = _tx, _tz\n"
            "                            del _o4_sim_target[_sid]\n"
            "                        else:\n"
            "                            _cur[0] += (_dx / _dist) * _step\n"
            "                            _cur[2] += (_dz / _dist) * _step\n"
            "                    _x, _y, _zpos = _cur[0], _cur[1], _cur[2]\n"
            "                    _asp = getattr(_si, 'primary_aspiration', None)\n"
            "                    _asp_name = getattr(_asp, '__name__', '') if _asp else ''\n"
            "                    _age = getattr(_si, 'age', '')\n"
            "                    _age_name = getattr(_age, 'name', str(_age))\n"
            "                    _lines.append('SIM\\t%d\\t%s\\t%s\\t%s\\t%d\\t%.3f\\t%.3f\\t%.3f\\t%s' % (\n"
            "                        _si.id, str(_si.first_name).replace('\\t', ' '),\n"
            "                        str(_si.last_name).replace('\\t', ' '), _age_name,\n"
            "                        int(getattr(_si, 'species', 1)), _x, _y, _zpos, _asp_name))\n"
            "                    try:\n"
            "                        _out = _si.get_outfits() if hasattr(_si, 'get_outfits') else None\n"
            "                        if _out is not None:\n"
            "                            _cur_out = _out.get_outfit_for_category(0)\n"
            "                            if _cur_out is not None and getattr(_cur_out, 'part_ids', None):\n"
            "                                _pcsv = ','.join('%x' % int(_pid) for _pid in _cur_out.part_ids[:32] if _pid)\n"
            "                                if _pcsv:\n"
            "                                    _lines.append('SIMPARTS\\t%d\\t%s' % (_si.id, _pcsv))\n"
            "                    except Exception: pass\n"
            "                    try:\n"
            "                        _ct = getattr(_si, 'commodity_tracker', None)\n"
            "                        if _ct is not None:\n"
            "                            for _mname in ('motive_Hunger','motive_Social','motive_Energy','motive_Hygiene','motive_Bladder','motive_Fun'):\n"
            "                                for _inst in _ct.get_all_commodities():\n"
            "                                    _cn = getattr(type(_inst), '__name__', '')\n"
            "                                    if _cn == _mname:\n"
            "                                        _lines.append('MOTIVE\\t%d\\t%s\\t%.1f' % (_si.id, _mname[7:], float(_inst.get_value())))\n"
            "                    except Exception: pass\n"
            "            _lines.append('END')\n"
            "            _conn.sendall(('\\n'.join(_lines) + '\\n').encode('utf-8'))\n"
            "            _o4_t.sleep(0.25)\n"
            "    except (BrokenPipeError, ConnectionResetError, OSError):\n"
            "        print('[LIVE SERVER] Viewer disconnected.', flush=True)\n"
            "    finally:\n"
            "        _conn.close()\n";
        if (!py.run_string(serve_code, error)) {
            std::cerr << "[OpenTS4 PyBoot] --serve-port failed: " << error << '\n';
            return 5;
        }
    }

    return 0;
}
