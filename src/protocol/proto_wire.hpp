// src/protocol/proto_wire.hpp
//
// Zero-dependency Protocol Buffers binary wire-format reader/writer.
// Allows OpenTS4 to inspect and serialize real TS4 save headers, DistributorOps,
// and _omega payloads while staying 100% wire-compatible with protobuf 2/3.

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace opents4::protocol {

// Standard protobuf wire types (3-bit tag suffix).
enum class WireType : uint8_t {
    Varint          = 0,
    Fixed64         = 1,
    LengthDelimited = 2,
    StartGroup      = 3,
    EndGroup        = 4,
    Fixed32         = 5,
};

// Single decoded protobuf field view referencing the caller's byte buffer.
struct ProtoField {
    uint32_t field_number = 0;
    WireType wire_type = WireType::Varint;
    uint64_t varint_value = 0;
    uint32_t fixed32_value = 0;
    uint64_t fixed64_value = 0;
    std::span<const uint8_t> bytes;
};

// Minimal sequential protobuf decoder over an immutable byte span.
class ProtoReader {
public:
    explicit ProtoReader(std::span<const uint8_t> data) noexcept : data_(data) {}

    [[nodiscard]] bool eof() const noexcept { return pos_ >= data_.size(); }
    [[nodiscard]] size_t position() const noexcept { return pos_; }

    // Decode the next field. Returns false at EOF or on malformed input (check `error`).
    [[nodiscard]] bool read_next(ProtoField& field, std::string& error);

    // Helper: decode a base-128 varint from `data_` at `pos_`.
    [[nodiscard]] bool read_varint(uint64_t& out, std::string& error);

private:
    std::span<const uint8_t> data_;
    size_t pos_ = 0;
};

// Minimal protobuf wire-format encoder appending directly to a byte vector.
class ProtoWriter {
public:
    void write_varint_field(uint32_t field_number, uint64_t value);
    void write_fixed32_field(uint32_t field_number, uint32_t value);
    void write_fixed64_field(uint32_t field_number, uint64_t value);
    void write_bytes_field(uint32_t field_number, std::span<const uint8_t> bytes);
    void write_string_field(uint32_t field_number, std::string_view text);

    [[nodiscard]] const std::vector<uint8_t>& buffer() const noexcept { return buf_; }
    [[nodiscard]] std::vector<uint8_t> take_buffer() noexcept { return std::move(buf_); }

private:
    void append_varint(uint64_t value);
    void append_tag(uint32_t field_number, WireType wire_type);

    std::vector<uint8_t> buf_;
};

} // namespace opents4::protocol
