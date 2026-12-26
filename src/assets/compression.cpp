// src/assets/compression.cpp
//
// Implements safe, bounds-checked DBPF payload decompression for zlib (0x5A42)
// and EA RefPack/QFS (0xFFFF) streams. All copy ranges are validated against
// input and output buffer bounds to handle corrupt packages cleanly.

#include "assets/compression.hpp"

#include <cstring>
#include <zlib.h>

namespace opents4::assets {

namespace {

// Decompress a standard zlib stream into a pre-sized output buffer.
bool decompress_zlib(
    std::span<const uint8_t> input,
    uint32_t expected_size,
    std::vector<uint8_t>& output,
    std::string& error
) {
    output.assign(expected_size, 0);
    if (expected_size == 0) {
        return true;
    }

    z_stream stream{};
    stream.next_in = const_cast<Bytef*>(reinterpret_cast<const Bytef*>(input.data()));
    stream.avail_in = static_cast<uInt>(input.size());
    stream.next_out = reinterpret_cast<Bytef*>(output.data());
    stream.avail_out = static_cast<uInt>(output.size());

    if (inflateInit(&stream) != Z_OK) {
        error = "zlib inflateInit failed";
        return false;
    }

    const int status = inflate(&stream, Z_FINISH);
    inflateEnd(&stream);

    if (status != Z_STREAM_END && status != Z_OK) {
        error = "zlib inflate failed with code " + std::to_string(status);
        return false;
    }
    if (stream.total_out != expected_size) {
        error = "zlib output size mismatch: got " + std::to_string(stream.total_out)
                + ", expected " + std::to_string(expected_size);
        return false;
    }
    return true;
}

} // namespace

const char* compression_type_name(uint16_t raw_type) noexcept {
    switch (static_cast<CompressionType>(raw_type)) {
        case CompressionType::Uncompressed: return "Uncompressed";
        case CompressionType::Zlib:         return "Zlib (0x5A42)";
        case CompressionType::Deleted:      return "Deleted (0xFFE0)";
        case CompressionType::RefPack:      return "RefPack (0xFFFF)";
        default:                            return "Unknown";
    }
}

bool decompress_refpack(
    std::span<const uint8_t> input,
    uint32_t expected_size,
    std::vector<uint8_t>& output,
    std::string& error
) {
    if (input.size() < 2) {
        error = "RefPack stream too short for header";
        return false;
    }

    size_t pos = 0;
    const uint8_t hdr0 = input[pos++];
    const uint8_t hdr1 = input[pos++];

    // Standard EA RefPack signature check (low nibble 0xFB on second byte).
    if (hdr1 != 0xFB) {
        error = "Invalid RefPack header signature";
        return false;
    }

    // Header flag bit 0x01 indicates an extra 3-byte/4-byte compressed-size field.
    const bool large_size = (hdr0 & 0x80) != 0;
    const size_t size_bytes = large_size ? 4 : 3;

    // Optional compressed size precedes the uncompressed size when bit 0x01 is set.
    if ((hdr0 & 0x01) != 0) {
        if (pos + size_bytes > input.size()) {
            error = "RefPack header truncated (compressed size)";
            return false;
        }
        pos += size_bytes;
    }

    if (pos + size_bytes > input.size()) {
        error = "RefPack header truncated (uncompressed size)";
        return false;
    }

    uint32_t header_uncompressed = 0;
    for (size_t i = 0; i < size_bytes; ++i) {
        header_uncompressed = (header_uncompressed << 8) | input[pos++];
    }

    const uint32_t target_size = (expected_size != 0) ? expected_size : header_uncompressed;
    output.clear();
    output.reserve(target_size);

    // Main LZ77 opcode loop (see EA RefPack / QFS specification).
    while (pos < input.size()) {
        const uint8_t b0 = input[pos++];
        uint32_t literal_count = 0;
        uint32_t copy_count = 0;
        uint32_t copy_offset = 0;
        bool stop = false;

        if ((b0 & 0x80) == 0) {
            // 2-byte command: 0oocccpp
            if (pos >= input.size()) {
                error = "RefPack truncated in 2-byte opcode";
                return false;
            }
            const uint8_t b1 = input[pos++];
            literal_count = b0 & 0x03;
            copy_count = ((b0 & 0x1C) >> 2) + 3;
            copy_offset = (static_cast<uint32_t>(b0 & 0x60) << 3) + b1 + 1;
        } else if ((b0 & 0x40) == 0) {
            // 3-byte command: 10cccccc ppoooooo oooooooo
            if (pos + 2 > input.size()) {
                error = "RefPack truncated in 3-byte opcode";
                return false;
            }
            const uint8_t b1 = input[pos++];
            const uint8_t b2 = input[pos++];
            literal_count = (b1 & 0xC0) >> 6;
            copy_count = (b0 & 0x3F) + 4;
            copy_offset = (static_cast<uint32_t>(b1 & 0x3F) << 8) + b2 + 1;
        } else if ((b0 & 0x20) == 0) {
            // 4-byte command: 110pccoo oooooooo oooooooo cccccccc
            if (pos + 3 > input.size()) {
                error = "RefPack truncated in 4-byte opcode";
                return false;
            }
            const uint8_t b1 = input[pos++];
            const uint8_t b2 = input[pos++];
            const uint8_t b3 = input[pos++];
            literal_count = b0 & 0x03;
            copy_count = ((static_cast<uint32_t>(b0 & 0x0C) << 6) | b3) + 5;
            copy_offset = (static_cast<uint32_t>(b0 & 0x10) << 12)
                        + (static_cast<uint32_t>(b1) << 8) + b2 + 1;
        } else if (b0 < 0xFC) {
            // 1-byte literal run: 111ppppp
            literal_count = ((b0 & 0x1F) + 1) * 4;
        } else {
            // Stop code: 111111pp
            literal_count = b0 & 0x03;
            stop = true;
        }

        if (pos + literal_count > input.size()) {
            error = "RefPack literal run exceeds input size";
            return false;
        }
        if (output.size() + literal_count > target_size) {
            error = "RefPack literal run exceeds expected output size";
            return false;
        }
        output.insert(output.end(), input.data() + pos, input.data() + pos + literal_count);
        pos += literal_count;

        if (copy_count > 0) {
            if (copy_offset == 0 || copy_offset > output.size()) {
                error = "RefPack back-reference out of range";
                return false;
            }
            if (output.size() + copy_count > target_size) {
                error = "RefPack copy run exceeds expected output size";
                return false;
            }
            // Byte-by-byte copy handles overlapping LZ77 ranges correctly.
            for (uint32_t i = 0; i < copy_count; ++i) {
                output.push_back(output[output.size() - copy_offset]);
            }
        }

        if (stop) {
            break;
        }
    }

    if (expected_size != 0 && output.size() != expected_size) {
        error = "RefPack output size mismatch: got " + std::to_string(output.size())
                + ", expected " + std::to_string(expected_size);
        return false;
    }
    return true;
}

bool decompress_payload(
    uint16_t compression_type,
    std::span<const uint8_t> input,
    uint32_t expected_size,
    std::vector<uint8_t>& output,
    std::string& error
) {
    switch (static_cast<CompressionType>(compression_type)) {
        case CompressionType::Uncompressed:
            if (input.size() < expected_size) {
                error = "Uncompressed payload shorter than expected size";
                return false;
            }
            output.assign(input.begin(), input.begin() + expected_size);
            return true;

        case CompressionType::Deleted:
            output.clear();
            return true;

        case CompressionType::Zlib:
            return decompress_zlib(input, expected_size, output, error);

        case CompressionType::RefPack:
            return decompress_refpack(input, expected_size, output, error);

        default:
            error = "Unsupported DBPF compression type: " + std::to_string(compression_type);
            return false;
    }
}

} // namespace opents4::assets
