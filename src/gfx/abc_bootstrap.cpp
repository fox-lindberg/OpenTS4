// src/gfx/abc_bootstrap.cpp
//
// Clean-room AVM2 bytecode emitter for OpenTS4's tiny olympus static-delegate
// bootstrap DoABC2 tag. Runs eagerly (flags = 0) before SymbolClass/ShowFrame.

#include "gfx/abc_bootstrap.hpp"

#include <cstddef>
#include <string>

namespace opents4::gfx {

namespace {

void write_u16_le(std::vector<uint8_t>& out, uint16_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
}

void write_u32_le(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
}

void write_u30(std::vector<uint8_t>& out, uint32_t v) {
    do {
        uint8_t b = static_cast<uint8_t>(v & 0x7Fu);
        v >>= 7u;
        if (v != 0) b |= 0x80u;
        out.push_back(b);
    } while (v != 0);
}

void write_s24(std::vector<uint8_t>& out, int32_t v) {
    const uint32_t u = static_cast<uint32_t>(v);
    out.push_back(static_cast<uint8_t>(u & 0xFFu));
    out.push_back(static_cast<uint8_t>((u >> 8) & 0xFFu));
    out.push_back(static_cast<uint8_t>((u >> 16) & 0xFFu));
}

void write_string(std::vector<uint8_t>& out, const std::string& s) {
    write_u30(out, static_cast<uint32_t>(s.size()));
    out.insert(out.end(), s.begin(), s.end());
}

struct AbcMethodBody {
    uint32_t method_idx = 0;
    uint32_t max_stack = 4;
    uint32_t local_count = 2;
    uint32_t init_scope_depth = 0;
    uint32_t max_scope_depth = 1;
    std::vector<uint8_t> code;
};

} // namespace

std::vector<uint8_t> build_olympus_bootstrap_doabc2(
    bool install_lockey,
    bool install_tuning_tags
) {
    if (!install_lockey && !install_tuning_tags) {
        return {};
    }

    // String pool (1-indexed; index 0 is implicit "").
    const std::vector<std::string> strings = {
        "olympus.localization",       // 1
        "LocKey",                     // 2
        "sGetLocalizedStringFunc",    // 3
        "olympus.utils",              // 4
        "TuningTagsUtils",            // 5
        "sGetTagForHashFunc",         // 6
        "sGetTagHashNameFunc",        // 7
        "sGetTagCategoryForTagFunc",  // 8
        "hash",                       // 9
        "toString",                   // 10
        "http://adobe.com/AS3/2006/builtin", // 11
        "[0x",                        // 12
        "]",                          // 13
        "tag_",                       // 14
        "",                           // 15 (explicit empty string for pushstring)
        "flash.external",             // 16
        "ExternalInterface",          // 17
        "call",                       // 18
        "OpenTS4.GetLocString",       // 19
    };
    constexpr uint32_t S_NS_LOC = 1;
    constexpr uint32_t S_LOCKEY = 2;
    constexpr uint32_t S_LOCFUNC = 3;
    constexpr uint32_t S_NS_UTILS = 4;
    constexpr uint32_t S_TAGS = 5;
    constexpr uint32_t S_TAG_FOR_HASH = 6;
    constexpr uint32_t S_TAG_NAME = 7;
    constexpr uint32_t S_TAG_CAT = 8;
    constexpr uint32_t S_HASH = 9;
    constexpr uint32_t S_TOSTR = 10;
    constexpr uint32_t S_AS3_NS = 11;
    constexpr uint32_t S_PREFIX = 12;
    constexpr uint32_t S_SUFFIX = 13;
    constexpr uint32_t S_TAG_PREFIX = 14;
    constexpr uint32_t S_EMPTY = 15;
    constexpr uint32_t S_NS_EXT = 16;
    constexpr uint32_t S_EI = 17;
    constexpr uint32_t S_CALL = 18;
    constexpr uint32_t S_GET_LOC = 19;

    // Namespace pool (1-indexed).
    // 1: PackageNamespace("")
    // 2: PackageNamespace("olympus.localization")
    // 3: PackageNamespace("olympus.utils")
    // 4: Namespace("http://adobe.com/AS3/2006/builtin")
    // 5: PackageNamespace("flash.external")
    constexpr uint32_t NS_EMPTY = 1;
    constexpr uint32_t NS_LOC = 2;
    constexpr uint32_t NS_UTILS = 3;
    constexpr uint32_t NS_AS3 = 4;
    constexpr uint32_t NS_EXT = 5;

    // Namespace set pool (1-indexed).
    // 1: [NS_EMPTY, NS_AS3] for uint.toString(16)
    constexpr uint32_t NSS_TOSTR = 1;

    // Multiname pool (1-indexed).
    constexpr uint32_t MN_LOCKEY = 1;        // QName(NS_LOC, "LocKey")
    constexpr uint32_t MN_LOCFUNC = 2;       // QName(NS_EMPTY, "sGetLocalizedStringFunc")
    constexpr uint32_t MN_TAGS = 3;          // QName(NS_UTILS, "TuningTagsUtils")
    constexpr uint32_t MN_TAG_FOR_HASH = 4;  // QName(NS_EMPTY, "sGetTagForHashFunc")
    constexpr uint32_t MN_TAG_NAME = 5;      // QName(NS_EMPTY, "sGetTagHashNameFunc")
    constexpr uint32_t MN_TAG_CAT = 6;       // QName(NS_EMPTY, "sGetTagCategoryForTagFunc")
    constexpr uint32_t MN_HASH = 7;          // QName(NS_EMPTY, "hash")
    constexpr uint32_t MN_TOSTR = 8;         // Multiname("toString", NSS_TOSTR)
    constexpr uint32_t MN_EI = 9;            // QName(NS_EXT, "ExternalInterface")
    constexpr uint32_t MN_CALL = 10;         // QName(NS_EMPTY, "call")

    // Methods:
    //   0: script_init()
    //   1: loc_fallback(k)
    //   2: tag_for_hash_fallback(h)
    //   3: tag_hash_name_fallback(h)
    //   4: tag_category_fallback(t)
    constexpr uint32_t M_INIT = 0;
    constexpr uint32_t M_LOC = 1;
    constexpr uint32_t M_TAG_HASH = 2;
    constexpr uint32_t M_TAG_NAME = 3;
    constexpr uint32_t M_TAG_CAT = 4;

    // Body 0: script_init()
    AbcMethodBody b_init;
    b_init.method_idx = M_INIT;
    b_init.max_stack = 3;
    b_init.local_count = 1;
    b_init.code.push_back(0xD0); // getlocal_0
    b_init.code.push_back(0x30); // pushscope
    if (install_lockey) {
        b_init.code.push_back(0x60); write_u30(b_init.code, MN_LOCKEY);
        b_init.code.push_back(0x40); write_u30(b_init.code, M_LOC);
        b_init.code.push_back(0x61); write_u30(b_init.code, MN_LOCFUNC);
    }
    if (install_tuning_tags) {
        b_init.code.push_back(0x60); write_u30(b_init.code, MN_TAGS);
        b_init.code.push_back(0x40); write_u30(b_init.code, M_TAG_HASH);
        b_init.code.push_back(0x61); write_u30(b_init.code, MN_TAG_FOR_HASH);

        b_init.code.push_back(0x60); write_u30(b_init.code, MN_TAGS);
        b_init.code.push_back(0x40); write_u30(b_init.code, M_TAG_NAME);
        b_init.code.push_back(0x61); write_u30(b_init.code, MN_TAG_NAME);

        b_init.code.push_back(0x60); write_u30(b_init.code, MN_TAGS);
        b_init.code.push_back(0x40); write_u30(b_init.code, M_TAG_CAT);
        b_init.code.push_back(0x61); write_u30(b_init.code, MN_TAG_CAT);
    }
    b_init.code.push_back(0x47); // returnvoid

    // Body 1: loc_fallback(k) -> STBL lookup via ExternalInterface.call("OpenTS4.GetLocString", h),
    // falling back to "[0xHEX]" on miss or "" if k/hash is null/zero.
    AbcMethodBody b_loc;
    b_loc.method_idx = M_LOC;
    b_loc.max_stack = 5;
    b_loc.local_count = 3; // 0=this, 1=k, 2=hash
    auto patch_s24 = [&](size_t jmp_pos, size_t target_pos) {
        const int32_t rel = static_cast<int32_t>(target_pos - (jmp_pos + 3));
        b_loc.code[jmp_pos + 0] = static_cast<uint8_t>(rel & 0xFF);
        b_loc.code[jmp_pos + 1] = static_cast<uint8_t>((rel >> 8) & 0xFF);
        b_loc.code[jmp_pos + 2] = static_cast<uint8_t>((rel >> 16) & 0xFF);
    };
    b_loc.code.push_back(0xD0); // getlocal_0
    b_loc.code.push_back(0x30); // pushscope
    b_loc.code.push_back(0xD1); // getlocal_1
    b_loc.code.push_back(0x12); // iffalse ret_empty
    const size_t j_empty1 = b_loc.code.size(); write_s24(b_loc.code, 0);
    b_loc.code.push_back(0xD1); // getlocal_1
    b_loc.code.push_back(0x66); write_u30(b_loc.code, MN_HASH); // .hash
    b_loc.code.push_back(0x74); // convert_u
    b_loc.code.push_back(0x2A); // dup
    b_loc.code.push_back(0x12); // iffalse pop_ret_empty
    const size_t j_empty2 = b_loc.code.size(); write_s24(b_loc.code, 0);
    b_loc.code.push_back(0xD6); // setlocal_2 (hash)
    // Call ExternalInterface.call("OpenTS4.GetLocString", hash)
    b_loc.code.push_back(0x60); write_u30(b_loc.code, MN_EI);
    b_loc.code.push_back(0x2C); write_u30(b_loc.code, S_GET_LOC);
    b_loc.code.push_back(0xD2); // getlocal_2
    b_loc.code.push_back(0x46); write_u30(b_loc.code, MN_CALL); write_u30(b_loc.code, 2);
    b_loc.code.push_back(0x2A); // dup
    b_loc.code.push_back(0x12); // iffalse pop_fallback
    const size_t j_fb1 = b_loc.code.size(); write_s24(b_loc.code, 0);
    b_loc.code.push_back(0x85); // coerce_s
    b_loc.code.push_back(0x2A); // dup
    b_loc.code.push_back(0x12); // iffalse pop_fallback
    const size_t j_fb2 = b_loc.code.size(); write_s24(b_loc.code, 0);
    b_loc.code.push_back(0x48); // returnvalue (STBL hit!)
    // pop_fallback:
    const size_t fb_pos = b_loc.code.size();
    patch_s24(j_fb1, fb_pos);
    patch_s24(j_fb2, fb_pos);
    b_loc.code.push_back(0x29); // pop
    b_loc.code.push_back(0x2C); write_u30(b_loc.code, S_PREFIX); // "[0x"
    b_loc.code.push_back(0xD2);                                   // getlocal_2 (hash)
    b_loc.code.push_back(0x24); b_loc.code.push_back(16);        // pushbyte 16
    b_loc.code.push_back(0x46); write_u30(b_loc.code, MN_TOSTR); write_u30(b_loc.code, 1);
    b_loc.code.push_back(0xA0);                                   // add
    b_loc.code.push_back(0x2C); write_u30(b_loc.code, S_SUFFIX); // "]"
    b_loc.code.push_back(0xA0);                                   // add
    b_loc.code.push_back(0x48);                                   // returnvalue
    // pop_ret_empty:
    const size_t pop_empty_pos = b_loc.code.size();
    patch_s24(j_empty2, pop_empty_pos);
    b_loc.code.push_back(0x29); // pop
    // ret_empty:
    const size_t empty_pos = b_loc.code.size();
    patch_s24(j_empty1, empty_pos);
    b_loc.code.push_back(0x2C); write_u30(b_loc.code, S_EMPTY);  // ""
    b_loc.code.push_back(0x48);                                   // returnvalue

    // Body 2: tag_for_hash_fallback(h) -> h != 0 ? uint(h) : 1
    // Returning non-zero avoids TuningTagsUtils.GetGroup throwing "Tag X in group is not defined".
    AbcMethodBody b_tag_hash;
    b_tag_hash.method_idx = M_TAG_HASH;
    b_tag_hash.max_stack = 3;
    b_tag_hash.local_count = 2;
    b_tag_hash.code.push_back(0xD0); // getlocal_0
    b_tag_hash.code.push_back(0x30); // pushscope
    b_tag_hash.code.push_back(0xD1); // getlocal_1
    b_tag_hash.code.push_back(0x74); // convert_u
    b_tag_hash.code.push_back(0x2A); // dup
    b_tag_hash.code.push_back(0x11); // iftrue +4
    write_s24(b_tag_hash.code, 4);
    b_tag_hash.code.push_back(0x29); // pop
    b_tag_hash.code.push_back(0x24); b_tag_hash.code.push_back(1); // pushbyte 1
    b_tag_hash.code.push_back(0x74); // convert_u
    b_tag_hash.code.push_back(0x48); // returnvalue

    // Body 3: tag_hash_name_fallback(h) -> "tag_" + String(h)
    AbcMethodBody b_tag_name;
    b_tag_name.method_idx = M_TAG_NAME;
    b_tag_name.max_stack = 3;
    b_tag_name.local_count = 2;
    b_tag_name.code.push_back(0xD0); // getlocal_0
    b_tag_name.code.push_back(0x30); // pushscope
    b_tag_name.code.push_back(0x2C); write_u30(b_tag_name.code, S_TAG_PREFIX);
    b_tag_name.code.push_back(0xD1); // getlocal_1
    b_tag_name.code.push_back(0x70); // convert_s
    b_tag_name.code.push_back(0xA0); // add
    b_tag_name.code.push_back(0x48); // returnvalue

    // Body 4: tag_category_fallback(t) -> uint(0)
    AbcMethodBody b_tag_cat;
    b_tag_cat.method_idx = M_TAG_CAT;
    b_tag_cat.max_stack = 2;
    b_tag_cat.local_count = 2;
    b_tag_cat.code.push_back(0xD0); // getlocal_0
    b_tag_cat.code.push_back(0x30); // pushscope
    b_tag_cat.code.push_back(0x24); b_tag_cat.code.push_back(0); // pushbyte 0
    b_tag_cat.code.push_back(0x74); // convert_u
    b_tag_cat.code.push_back(0x48); // returnvalue

    const AbcMethodBody bodies[] = {b_init, b_loc, b_tag_hash, b_tag_name, b_tag_cat};

    // Assemble DoABC2 payload: flags(u32=0), name(NUL-terminated), ABC bytecode.
    std::vector<uint8_t> out;
    out.reserve(512);
    write_u32_le(out, 0u); // flags = 0 (eagerly run script initializer)
    const char kAbcName[] = "opents4_bootstrap";
    out.insert(out.end(), kAbcName, kAbcName + sizeof(kAbcName)); // includes trailing NUL

    // ABC header: minor=16, major=46
    write_u16_le(out, 16u);
    write_u16_le(out, 46u);

    // Constant pool: ints, uints, doubles (empty)
    write_u30(out, 0u); // int_count
    write_u30(out, 0u); // uint_count
    write_u30(out, 0u); // double_count

    // Strings
    write_u30(out, static_cast<uint32_t>(strings.size() + 1u));
    for (const auto& s : strings) {
        write_string(out, s);
    }

    // Namespaces
    write_u30(out, 6u);
    out.push_back(0x16); write_u30(out, S_EMPTY);    // 1: PackageNamespace("")
    out.push_back(0x16); write_u30(out, S_NS_LOC);   // 2: PackageNamespace("olympus.localization")
    out.push_back(0x16); write_u30(out, S_NS_UTILS); // 3: PackageNamespace("olympus.utils")
    out.push_back(0x08); write_u30(out, S_AS3_NS);   // 4: Namespace("http://adobe.com/AS3/2006/builtin")
    out.push_back(0x16); write_u30(out, S_NS_EXT);   // 5: PackageNamespace("flash.external")

    // Namespace sets
    write_u30(out, 2u);
    write_u30(out, 2u); write_u30(out, NS_EMPTY); write_u30(out, NS_AS3); // 1: NSS_TOSTR

    // Multinames
    write_u30(out, 11u);
    out.push_back(0x07); write_u30(out, NS_LOC);   write_u30(out, S_LOCKEY);       // 1
    out.push_back(0x07); write_u30(out, NS_EMPTY); write_u30(out, S_LOCFUNC);      // 2
    out.push_back(0x07); write_u30(out, NS_UTILS); write_u30(out, S_TAGS);         // 3
    out.push_back(0x07); write_u30(out, NS_EMPTY); write_u30(out, S_TAG_FOR_HASH); // 4
    out.push_back(0x07); write_u30(out, NS_EMPTY); write_u30(out, S_TAG_NAME);     // 5
    out.push_back(0x07); write_u30(out, NS_EMPTY); write_u30(out, S_TAG_CAT);      // 6
    out.push_back(0x07); write_u30(out, NS_EMPTY); write_u30(out, S_HASH);         // 7
    out.push_back(0x09); write_u30(out, S_TOSTR);  write_u30(out, NSS_TOSTR);      // 8
    out.push_back(0x07); write_u30(out, NS_EXT);   write_u30(out, S_EI);           // 9
    out.push_back(0x07); write_u30(out, NS_EMPTY); write_u30(out, S_CALL);         // 10

    // Method signatures (5 methods)
    write_u30(out, 5u);
    // Method 0: () -> *
    write_u30(out, 0u); write_u30(out, 0u); write_u30(out, 0u); out.push_back(0u);
    // Methods 1..4: (*) -> *
    for (int i = 0; i < 4; ++i) {
        write_u30(out, 1u); // param_count = 1
        write_u30(out, 0u); // return_type = *
        write_u30(out, 0u); // param[0] = *
        write_u30(out, 0u); // name = ""
        out.push_back(0u);  // flags = 0
    }

    // Metadata (0) & classes (0)
    write_u30(out, 0u);
    write_u30(out, 0u);

    // Scripts (1): init = method 0, 0 traits
    write_u30(out, 1u);
    write_u30(out, M_INIT);
    write_u30(out, 0u);

    // Method bodies (5)
    write_u30(out, 5u);
    for (const auto& b : bodies) {
        write_u30(out, b.method_idx);
        write_u30(out, b.max_stack);
        write_u30(out, b.local_count);
        write_u30(out, b.init_scope_depth);
        write_u30(out, b.max_scope_depth);
        write_u30(out, static_cast<uint32_t>(b.code.size()));
        out.insert(out.end(), b.code.begin(), b.code.end());
        write_u30(out, 0u); // exception_count = 0
        write_u30(out, 0u); // trait_count = 0
    }

    return out;
}

} // namespace opents4::gfx
