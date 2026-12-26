// src/protocol/proto_wire.cpp
//
// Bounds-checked implementation of Protocol Buffers wire encoding/decoding.

#include "protocol/proto_wire.hpp"

namespace opents4::protocol {

bool ProtoReader::read_varint(uint64_t& out, std::string& error) {
    out = 0;
    unsigned shift = 0;
    while (pos_ < data_.size()) {
        const uint8_t byte = data_[pos_++];
        out |= static_cast<uint64_t>(byte & 0x7Fu) << shift;
        if ((byte & 0x80u) == 0) {
            return true;
        }
        shift += 7;
        if (shift >= 70) {
            error = "Protobuf varint overflow (exceeded 10 bytes)";
            return false;
        }
    }
    error = "Protobuf varint truncated at EOF";
    return false;
}

bool ProtoReader::read_next(ProtoField& field, std::string& error) {
    field = {};
    if (eof()) {
        return false;
    }

    uint64_t tag = 0;
    if (!read_varint(tag, error)) {
        return false;
    }

    field.field_number = static_cast<uint32_t>(tag >> 3);
    field.wire_type = static_cast<WireType>(tag & 0x07u);

    if (field.field_number == 0) {
        error = "Invalid protobuf field number 0";
        return false;
    }

    switch (field.wire_type) {
        case WireType::Varint:
            return read_varint(field.varint_value, error);

        case WireType::Fixed64:
            if (pos_ + 8 > data_.size()) {
                error = "Protobuf fixed64 truncated";
                return false;
            }
            field.fixed64_value = 0;
            for (int i = 0; i < 8; ++i) {
                field.fixed64_value |= static_cast<uint64_t>(data_[pos_ + i]) << (i * 8);
            }
            pos_ += 8;
            return true;

        case WireType::LengthDelimited: {
            uint64_t len = 0;
            if (!read_varint(len, error)) {
                return false;
            }
            if (len > data_.size() - pos_) {
                error = "Protobuf length-delimited field exceeds buffer bounds";
                return false;
            }
            field.bytes = data_.subspan(pos_, static_cast<size_t>(len));
            pos_ += static_cast<size_t>(len);
            return true;
        }

        case WireType::Fixed32:
            if (pos_ + 4 > data_.size()) {
                error = "Protobuf fixed32 truncated";
                return false;
            }
            field.fixed32_value = static_cast<uint32_t>(data_[pos_])
                                | (static_cast<uint32_t>(data_[pos_ + 1]) << 8)
                                | (static_cast<uint32_t>(data_[pos_ + 2]) << 16)
                                | (static_cast<uint32_t>(data_[pos_ + 3]) << 24);
            pos_ += 4;
            return true;

        default:
            error = "Unsupported protobuf wire type "
                    + std::to_string(static_cast<unsigned>(field.wire_type));
            return false;
    }
}

void ProtoWriter::append_varint(uint64_t value) {
    while (value >= 0x80u) {
        buf_.push_back(static_cast<uint8_t>((value & 0x7Fu) | 0x80u));
        value >>= 7;
    }
    buf_.push_back(static_cast<uint8_t>(value));
}

void ProtoWriter::append_tag(uint32_t field_number, WireType wire_type) {
    const uint64_t tag = (static_cast<uint64_t>(field_number) << 3)
                       | static_cast<uint64_t>(wire_type);
    append_varint(tag);
}

void ProtoWriter::write_varint_field(uint32_t field_number, uint64_t value) {
    append_tag(field_number, WireType::Varint);
    append_varint(value);
}

void ProtoWriter::write_fixed32_field(uint32_t field_number, uint32_t value) {
    append_tag(field_number, WireType::Fixed32);
    for (int i = 0; i < 4; ++i) {
        buf_.push_back(static_cast<uint8_t>((value >> (i * 8)) & 0xFFu));
    }
}

void ProtoWriter::write_fixed64_field(uint32_t field_number, uint64_t value) {
    append_tag(field_number, WireType::Fixed64);
    for (int i = 0; i < 8; ++i) {
        buf_.push_back(static_cast<uint8_t>((value >> (i * 8)) & 0xFFu));
    }
}

void ProtoWriter::write_bytes_field(uint32_t field_number, std::span<const uint8_t> bytes) {
    append_tag(field_number, WireType::LengthDelimited);
    append_varint(bytes.size());
    buf_.insert(buf_.end(), bytes.begin(), bytes.end());
}

void ProtoWriter::write_string_field(uint32_t field_number, std::string_view text) {
    const auto* ptr = reinterpret_cast<const uint8_t*>(text.data());
    write_bytes_field(field_number, std::span<const uint8_t>(ptr, text.size()));
}

} // namespace opents4::protocol
