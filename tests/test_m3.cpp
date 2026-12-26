// tests/test_m3.cpp
//
// Unit tests for Milestone 3: Resource.cfg parsing, OmegaBus dispatch,
// CommandRegistry execution, and protobuf binary wire round-trips.

#include "assets/resource_cfg.hpp"
#include "protocol/commands.hpp"
#include "protocol/omega_bus.hpp"
#include "protocol/proto_wire.hpp"

#include <iostream>
#include <string>
#include <vector>

namespace {

int test_resource_cfg() {
    int failures = 0;
    const std::string cfg_text =
        "# Sample TS4 Mods/Resource.cfg\n"
        "Priority 500\n"
        "PackedFile *.package\n"
        "PackedFile */*.package\n"
        "Priority 1000\n"
        "PackedFile Overrides/*.package\n";

    opents4::assets::ResourceCfg cfg;
    std::string err;
    if (!cfg.parse(cfg_text, err)) {
        std::cerr << "[FAIL] ResourceCfg::parse failed: " << err << '\n';
        return 1;
    }
    if (cfg.rules().size() != 3) {
        std::cerr << "[FAIL] expected 3 Resource.cfg rules, got " << cfg.rules().size() << '\n';
        ++failures;
    } else {
        if (cfg.rules()[0].priority != 500 || cfg.rules()[0].pattern != "*.package") {
            std::cerr << "[FAIL] rule 0 mismatch\n";
            ++failures;
        }
        if (cfg.rules()[2].priority != 1000 || cfg.rules()[2].pattern != "Overrides/*.package") {
            std::cerr << "[FAIL] rule 2 mismatch\n";
            ++failures;
        }
    }
    return failures;
}

int test_omega_bus() {
    int failures = 0;
    opents4::protocol::OmegaBus bus;
    uint64_t seen_session = 0;
    size_t seen_len = 0;
    bool fallback_hit = false;

    bus.subscribe(42, [&](const opents4::protocol::OmegaMessage& msg) {
        seen_session = msg.session_id;
        seen_len = msg.payload.size();
    });
    bus.set_default_handler([&](const opents4::protocol::OmegaMessage&) {
        fallback_hit = true;
    });

    if (!bus.send(0xCAFEBABEULL, 42, {1, 2, 3})) {
        std::cerr << "[FAIL] OmegaBus failed to deliver subscribed message\n";
        ++failures;
    }
    if (seen_session != 0xCAFEBABEULL || seen_len != 3 || fallback_hit) {
        std::cerr << "[FAIL] OmegaBus payload/routing mismatch\n";
        ++failures;
    }

    if (!bus.send(1, 999, {9}) || !fallback_hit) {
        std::cerr << "[FAIL] OmegaBus default handler did not fire\n";
        ++failures;
    }
    if (bus.total_sent() != 2) {
        std::cerr << "[FAIL] OmegaBus total_sent mismatch\n";
        ++failures;
    }
    return failures;
}

int test_commands() {
    int failures = 0;
    opents4::protocol::CommandRegistry reg;
    reg.register_command("opents4.echo", opents4::protocol::CommandType::Live,
        [](const std::vector<std::string>& args, std::string& out) {
            out = args.empty() ? "" : args[0];
            return true;
        });

    std::string out;
    if (!reg.execute("OpenTS4.Echo \"hello world\"", out) || out != "hello world") {
        std::cerr << "[FAIL] CommandRegistry execution mismatch: '" << out << "'\n";
        ++failures;
    }
    if (reg.execute("does.not.exist", out)) {
        std::cerr << "[FAIL] CommandRegistry should fail unknown command\n";
        ++failures;
    }
    return failures;
}

int test_proto_wire() {
    int failures = 0;
    opents4::protocol::ProtoWriter writer;
    writer.write_varint_field(1, 130871220ULL);
    writer.write_string_field(2, "OpenTS4");
    writer.write_fixed32_field(3, 0x220557DAu);
    writer.write_fixed64_field(4, 0x0123456789ABCDEFULL);

    opents4::protocol::ProtoReader reader(writer.buffer());
    std::string err;
    opents4::protocol::ProtoField f;

    if (!reader.read_next(f, err) || f.field_number != 1 || f.varint_value != 130871220ULL) {
        std::cerr << "[FAIL] proto field 1 mismatch: " << err << '\n';
        ++failures;
    }
    if (!reader.read_next(f, err) || f.field_number != 2 ||
        std::string(reinterpret_cast<const char*>(f.bytes.data()), f.bytes.size()) != "OpenTS4") {
        std::cerr << "[FAIL] proto field 2 mismatch: " << err << '\n';
        ++failures;
    }
    if (!reader.read_next(f, err) || f.field_number != 3 || f.fixed32_value != 0x220557DAu) {
        std::cerr << "[FAIL] proto field 3 mismatch: " << err << '\n';
        ++failures;
    }
    if (!reader.read_next(f, err) || f.field_number != 4 || f.fixed64_value != 0x0123456789ABCDEFULL) {
        std::cerr << "[FAIL] proto field 4 mismatch: " << err << '\n';
        ++failures;
    }
    if (reader.read_next(f, err) || !err.empty()) {
        std::cerr << "[FAIL] proto reader expected clean EOF\n";
        ++failures;
    }
    return failures;
}

} // namespace

int run_m3_tests() {
    int failures = 0;
    failures += test_resource_cfg();
    failures += test_omega_bus();
    failures += test_commands();
    failures += test_proto_wire();
    return failures;
}
