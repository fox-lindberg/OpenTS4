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
        "addCallback",                // 20
        "OpenTS4.SendUIMessage",      // 21
        "olympus.io",                 // 22
        "CommunicationManager",       // 23
        "SendUIMessage",              // 24
        "tokens",                     // 25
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
    constexpr uint32_t S_ADD_CB = 20;
    constexpr uint32_t S_SEND_MSG_CB = 21;
    constexpr uint32_t S_NS_IO = 22;
    constexpr uint32_t S_COMM_MGR = 23;
    constexpr uint32_t S_SEND_UI_MSG = 24;
    constexpr uint32_t S_TOKENS = 25;

    // Namespace pool (1-indexed).
    // 1: PackageNamespace("")
    // 2: PackageNamespace("olympus.localization")
    // 3: PackageNamespace("olympus.utils")
    // 4: Namespace("http://adobe.com/AS3/2006/builtin")
    // 5: PackageNamespace("flash.external")
    // 6: PackageNamespace("olympus.io")
    constexpr uint32_t NS_EMPTY = 1;
    constexpr uint32_t NS_LOC = 2;
    constexpr uint32_t NS_UTILS = 3;
    constexpr uint32_t NS_AS3 = 4;
    constexpr uint32_t NS_EXT = 5;
    constexpr uint32_t NS_IO = 6;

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
    constexpr uint32_t MN_ADD_CB = 11;       // QName(NS_EMPTY, "addCallback")
    constexpr uint32_t MN_COMM_MGR = 12;     // QName(NS_IO, "CommunicationManager")
    constexpr uint32_t MN_SEND_UI_MSG = 13;  // QName(NS_EMPTY, "SendUIMessage")
    constexpr uint32_t MN_TOKENS = 14;       // QName(NS_EMPTY, "tokens")
    constexpr uint32_t MN_IDX = 15;          // MultinameL(NSS_EMPTY) for k.tokens[0]

    // Methods:
    //   0: script_init()
    //   1: loc_fallback(k)
    //   2: tag_for_hash_fallback(h)
    //   3: tag_hash_name_fallback(h)
    //   4: tag_category_fallback(t)
    //   5: send_ui_msg(msgName, msgObj)
    constexpr uint32_t M_INIT = 0;
    constexpr uint32_t M_LOC = 1;
    constexpr uint32_t M_TAG_HASH = 2;
    constexpr uint32_t M_TAG_NAME = 3;
    constexpr uint32_t M_TAG_CAT = 4;
    constexpr uint32_t M_SEND_MSG = 5;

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
    // Ensure CommunicationManager.instance exists (its constructor assigns instance = this)
    // so AddMessageListener and OpenTS4.SendUIMessage work in standalone Ruffle movies.
    b_init.code.push_back(0x5D); write_u30(b_init.code, MN_COMM_MGR);
    b_init.code.push_back(0x4A); write_u30(b_init.code, MN_COMM_MGR); write_u30(b_init.code, 0);
    b_init.code.push_back(0x29); // pop
    // Register ExternalInterface.addCallback("OpenTS4.SendUIMessage", send_ui_msg)
    // so C++ can push real UI messages (e.g. UpdateHouseholdMoney) into CommunicationManager.
    b_init.code.push_back(0x60); write_u30(b_init.code, MN_EI);
    b_init.code.push_back(0x2C); write_u30(b_init.code, S_SEND_MSG_CB);
    b_init.code.push_back(0x40); write_u30(b_init.code, M_SEND_MSG);
    b_init.code.push_back(0x4F); write_u30(b_init.code, MN_ADD_CB); write_u30(b_init.code, 2);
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
    // Call ExternalInterface.call("OpenTS4.GetLocString", hash, token0)
    b_loc.code.push_back(0x60); write_u30(b_loc.code, MN_EI);
    b_loc.code.push_back(0x2C); write_u30(b_loc.code, S_GET_LOC);
    b_loc.code.push_back(0xD2); // getlocal_2 (hash)
    // Extract k.tokens[0] if present (for {0.Money} etc.), else ""
    b_loc.code.push_back(0xD1);                                   // getlocal_1 (k)
    b_loc.code.push_back(0x66); write_u30(b_loc.code, MN_TOKENS); // k.tokens
    b_loc.code.push_back(0x2A);                                   // dup
    b_loc.code.push_back(0x12);                                   // iffalse no_tok
    const size_t j_notok = b_loc.code.size(); write_s24(b_loc.code, 0);
    b_loc.code.push_back(0x24); b_loc.code.push_back(0);          // pushbyte 0
    b_loc.code.push_back(0x66); write_u30(b_loc.code, MN_IDX);    // k.tokens[0]
    b_loc.code.push_back(0x10);                                   // jump do_call
    const size_t j_docall = b_loc.code.size(); write_s24(b_loc.code, 0);
    const size_t notok_pos = b_loc.code.size();
    patch_s24(j_notok, notok_pos);
    b_loc.code.push_back(0x29);                                   // pop (null/undefined tokens)
    b_loc.code.push_back(0x2C); write_u30(b_loc.code, S_EMPTY);   // ""
    const size_t docall_pos = b_loc.code.size();
    patch_s24(j_docall, docall_pos);
    b_loc.code.push_back(0x46); write_u30(b_loc.code, MN_CALL); write_u30(b_loc.code, 3);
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

    // Body 5: send_ui_msg(msgName, msgObj) -> return CommunicationManager.SendUIMessage(msgName, msgObj)
    AbcMethodBody b_send_msg;
    b_send_msg.method_idx = M_SEND_MSG;
    b_send_msg.max_stack = 4;
    b_send_msg.local_count = 3; // 0=this, 1=msgName, 2=msgObj
    b_send_msg.code.push_back(0xD0); // getlocal_0
    b_send_msg.code.push_back(0x30); // pushscope
    b_send_msg.code.push_back(0x60); write_u30(b_send_msg.code, MN_COMM_MGR);
    b_send_msg.code.push_back(0xD1); // getlocal_1
    b_send_msg.code.push_back(0xD2); // getlocal_2
    b_send_msg.code.push_back(0x46); write_u30(b_send_msg.code, MN_SEND_UI_MSG); write_u30(b_send_msg.code, 2);
    b_send_msg.code.push_back(0x48); // returnvalue

    const AbcMethodBody bodies[] = {b_init, b_loc, b_tag_hash, b_tag_name, b_tag_cat, b_send_msg};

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
    write_u30(out, 7u);
    out.push_back(0x16); write_u30(out, S_EMPTY);    // 1: PackageNamespace("")
    out.push_back(0x16); write_u30(out, S_NS_LOC);   // 2: PackageNamespace("olympus.localization")
    out.push_back(0x16); write_u30(out, S_NS_UTILS); // 3: PackageNamespace("olympus.utils")
    out.push_back(0x08); write_u30(out, S_AS3_NS);   // 4: Namespace("http://adobe.com/AS3/2006/builtin")
    out.push_back(0x16); write_u30(out, S_NS_EXT);   // 5: PackageNamespace("flash.external")
    out.push_back(0x16); write_u30(out, S_NS_IO);    // 6: PackageNamespace("olympus.io")

    // Namespace sets
    write_u30(out, 2u);
    write_u30(out, 2u); write_u30(out, NS_EMPTY); write_u30(out, NS_AS3); // 1: NSS_TOSTR

    // Multinames
    write_u30(out, 16u);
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
    out.push_back(0x07); write_u30(out, NS_EMPTY); write_u30(out, S_ADD_CB);       // 11
    out.push_back(0x07); write_u30(out, NS_IO);    write_u30(out, S_COMM_MGR);     // 12
    out.push_back(0x07); write_u30(out, NS_EMPTY); write_u30(out, S_SEND_UI_MSG);  // 13
    out.push_back(0x07); write_u30(out, NS_EMPTY); write_u30(out, S_TOKENS);       // 14
    out.push_back(0x1B); write_u30(out, NSS_TOSTR);                                // 15: MultinameL

    // Method signatures (6 methods)
    write_u30(out, 6u);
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
    // Method 5: (*, *) -> *
    write_u30(out, 2u);
    write_u30(out, 0u); // return_type = *
    write_u30(out, 0u); // param[0] = *
    write_u30(out, 0u); // param[1] = *
    write_u30(out, 0u); // name = ""
    out.push_back(0u);  // flags = 0

    // Metadata (0) & classes (0)
    write_u30(out, 0u);
    write_u30(out, 0u);

    // Scripts (1): init = method 0, 0 traits
    write_u30(out, 1u);
    write_u30(out, M_INIT);
    write_u30(out, 0u);

    // Method bodies (6)
    write_u30(out, 6u);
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

namespace {

bool read_u30(const uint8_t* data, size_t size, size_t& pos, uint32_t& out) noexcept {
    uint32_t val = 0;
    uint32_t shift = 0;
    for (int i = 0; i < 5; ++i) {
        if (pos >= size) return false;
        const uint8_t b = data[pos++];
        val |= static_cast<uint32_t>(b & 0x7Fu) << shift;
        if ((b & 0x80u) == 0) {
            out = val;
            return true;
        }
        shift += 7u;
    }
    return false;
}

bool skip_traits(const uint8_t* data, size_t size, size_t& pos) noexcept {
    uint32_t tc = 0;
    if (!read_u30(data, size, pos, tc)) return false;
    for (uint32_t i = 0; i < tc; ++i) {
        uint32_t nm = 0;
        if (!read_u30(data, size, pos, nm) || pos >= size) return false;
        const uint8_t kd = data[pos++];
        const uint8_t k = kd & 0x0Fu;
        uint32_t a = 0, b = 0, c = 0;
        if (k == 0 || k == 6) {
            if (!read_u30(data, size, pos, a) || !read_u30(data, size, pos, b) || !read_u30(data, size, pos, c))
                return false;
            if (c != 0) {
                if (pos >= size) return false;
                ++pos;
            }
        } else if (k == 1 || k == 2 || k == 3 || k == 4 || k == 5) {
            if (!read_u30(data, size, pos, a) || !read_u30(data, size, pos, b)) return false;
        } else {
            return false;
        }
        if (((kd >> 4) & 0x04u) != 0) {
            uint32_t mc = 0;
            if (!read_u30(data, size, pos, mc)) return false;
            for (uint32_t m = 0; m < mc; ++m) {
                if (!read_u30(data, size, pos, a)) return false;
            }
        }
    }
    return true;
}

} // namespace

uint32_t patch_gameplay_state_cinit_guard(std::vector<uint8_t>& doabc2_payload) {
    if (doabc2_payload.size() < 16) return 0;
    // Skip flags(u32) + NUL-terminated ABC name.
    size_t abc_start = 4;
    while (abc_start < doabc2_payload.size() && doabc2_payload[abc_start] != 0) ++abc_start;
    if (abc_start >= doabc2_payload.size()) return 0;
    ++abc_start;

    const uint8_t* data = doabc2_payload.data();
    const size_t size = doabc2_payload.size();
    size_t p = abc_start + 4; // minor, major

    uint32_t cnt = 0, tmp = 0;
    // ints, uints
    for (int t = 0; t < 2; ++t) {
        if (!read_u30(data, size, p, cnt)) return 0;
        for (uint32_t i = 1; i < cnt; ++i) {
            if (!read_u30(data, size, p, tmp)) return 0;
        }
    }
    // doubles
    if (!read_u30(data, size, p, cnt)) return 0;
    if (cnt > 1) p += static_cast<size_t>(cnt - 1) * 8u;
    if (p > size) return 0;
    // strings
    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<std::string> strs;
    strs.reserve(cnt);
    strs.emplace_back();
    for (uint32_t i = 1; i < cnt; ++i) {
        uint32_t slen = 0;
        if (!read_u30(data, size, p, slen) || p + slen > size) return 0;
        strs.emplace_back(reinterpret_cast<const char*>(data + p), slen);
        p += slen;
    }
    // namespaces
    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<uint32_t> ns_str;
    ns_str.reserve(cnt);
    ns_str.push_back(0);
    for (uint32_t i = 1; i < cnt; ++i) {
        if (p >= size) return 0;
        ++p; // kind
        uint32_t si = 0;
        if (!read_u30(data, size, p, si)) return 0;
        ns_str.push_back(si);
    }
    // ns_sets
    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 1; i < cnt; ++i) {
        uint32_t sc = 0;
        if (!read_u30(data, size, p, sc)) return 0;
        for (uint32_t j = 0; j < sc; ++j) {
            if (!read_u30(data, size, p, tmp)) return 0;
        }
    }
    // multinames
    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<std::string> mns;
    mns.reserve(cnt);
    mns.emplace_back();
    for (uint32_t i = 1; i < cnt; ++i) {
        if (p >= size) return 0;
        const uint8_t k = data[p++];
        if (k == 0x07 || k == 0x0D) {
            uint32_t nsi = 0, ni = 0;
            if (!read_u30(data, size, p, nsi) || !read_u30(data, size, p, ni)) return 0;
            const std::string& ns = (nsi < ns_str.size() && ns_str[nsi] < strs.size()) ? strs[ns_str[nsi]] : std::string{};
            const std::string& nm = (ni < strs.size()) ? strs[ni] : std::string{};
            mns.push_back(ns.empty() ? nm : (ns + "::" + nm));
        } else if (k == 0x0F || k == 0x10) {
            uint32_t ni = 0;
            if (!read_u30(data, size, p, ni)) return 0;
            mns.push_back((ni < strs.size()) ? strs[ni] : std::string{});
        } else if (k == 0x11 || k == 0x12) {
            mns.emplace_back();
        } else if (k == 0x09 || k == 0x0E) {
            uint32_t ni = 0, nss = 0;
            if (!read_u30(data, size, p, ni) || !read_u30(data, size, p, nss)) return 0;
            mns.push_back((ni < strs.size()) ? strs[ni] : std::string{});
        } else if (k == 0x1B || k == 0x1C) {
            if (!read_u30(data, size, p, tmp)) return 0;
            mns.emplace_back();
        } else if (k == 0x1D) {
            uint32_t mi = 0, tc = 0;
            if (!read_u30(data, size, p, mi) || !read_u30(data, size, p, tc)) return 0;
            for (uint32_t j = 0; j < tc; ++j) {
                if (!read_u30(data, size, p, tmp)) return 0;
            }
            mns.emplace_back();
        } else {
            return 0;
        }
    }
    // method_info
    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t pc = 0;
        if (!read_u30(data, size, p, pc) || !read_u30(data, size, p, tmp)) return 0;
        for (uint32_t j = 0; j < pc; ++j) {
            if (!read_u30(data, size, p, tmp)) return 0;
        }
        if (!read_u30(data, size, p, tmp) || p >= size) return 0;
        const uint8_t fl = data[p++];
        if ((fl & 0x08u) != 0) {
            uint32_t oc = 0;
            if (!read_u30(data, size, p, oc)) return 0;
            for (uint32_t j = 0; j < oc; ++j) {
                if (!read_u30(data, size, p, tmp) || p >= size) return 0;
                ++p;
            }
        }
        if ((fl & 0x80u) != 0) {
            for (uint32_t j = 0; j < pc; ++j) {
                if (!read_u30(data, size, p, tmp)) return 0;
            }
        }
    }
    // metadata
    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t ic = 0;
        if (!read_u30(data, size, p, tmp) || !read_u30(data, size, p, ic)) return 0;
        for (uint32_t j = 0; j < ic; ++j) {
            if (!read_u30(data, size, p, tmp) || !read_u30(data, size, p, tmp)) return 0;
        }
    }
    // instances: find UnfinishedBusinessAspirationUpdate::ParseObject method_idx
    if (!read_u30(data, size, p, cnt)) return 0;
    uint32_t target_method = UINT32_MAX;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t nm = 0, sn = 0, ic = 0, iinit = 0;
        if (!read_u30(data, size, p, nm) || !read_u30(data, size, p, sn) || p >= size) return 0;
        const uint8_t fl = data[p++];
        if ((fl & 0x08u) != 0 && !read_u30(data, size, p, tmp)) return 0;
        if (!read_u30(data, size, p, ic)) return 0;
        for (uint32_t j = 0; j < ic; ++j) {
            if (!read_u30(data, size, p, tmp)) return 0;
        }
        if (!read_u30(data, size, p, iinit)) return 0;
        const bool is_target = (nm < mns.size() && mns[nm] == "gamedata.Gameplay.shared::UnfinishedBusinessAspirationUpdate");
        uint32_t tc = 0;
        if (!read_u30(data, size, p, tc)) return 0;
        for (uint32_t t = 0; t < tc; ++t) {
            uint32_t tnm = 0;
            if (!read_u30(data, size, p, tnm) || p >= size) return 0;
            const uint8_t kd = data[p++];
            const uint8_t k = kd & 0x0Fu;
            uint32_t a = 0, b = 0, c = 0;
            if (k == 0 || k == 6) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b) || !read_u30(data, size, p, c)) return 0;
                if (c != 0) { if (p >= size) return 0; ++p; }
            } else if (k == 1 || k == 2 || k == 3) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b)) return 0;
                if (is_target && tnm < mns.size() && mns[tnm] == "ParseObject") {
                    target_method = b;
                }
            } else if (k == 4 || k == 5) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b)) return 0;
            } else {
                return 0;
            }
            if (((kd >> 4) & 0x04u) != 0) {
                uint32_t mc = 0;
                if (!read_u30(data, size, p, mc)) return 0;
                for (uint32_t m = 0; m < mc; ++m) {
                    if (!read_u30(data, size, p, a)) return 0;
                }
            }
        }
    }
    if (target_method == UINT32_MAX) return 0;
    // classes
    for (uint32_t i = 0; i < cnt; ++i) {
        if (!read_u30(data, size, p, tmp) || !skip_traits(data, size, p)) return 0;
    }
    // scripts
    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        if (!read_u30(data, size, p, tmp) || !skip_traits(data, size, p)) return 0;
    }
    // method bodies: patch the single cyclic GetAspirationObjectiveInfos(this.objectives) call
    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t mi = 0, clen = 0, ec = 0;
        if (!read_u30(data, size, p, mi)) return 0;
        for (int s = 0; s < 4; ++s) {
            if (!read_u30(data, size, p, tmp)) return 0;
        }
        if (!read_u30(data, size, p, clen) || p + clen > size) return 0;
        if (mi == target_method) {
            const size_t code_start = p;
            const size_t code_end = p + clen;
            size_t q = code_start;
            while (q + 8 < code_end) {
                // Match: getlex(0x60) GameplayStateData, getlocal_0(0xD0),
                //        getproperty(0x66) objectives, callproperty(0x46) GetAspirationObjectiveInfos(1)
                if (data[q] == 0x60) {
                    size_t r = q + 1;
                    uint32_t mn_cls = 0;
                    if (read_u30(data, code_end, r, mn_cls) &&
                        mn_cls < mns.size() &&
                        mns[mn_cls] == "gamedata.Gameplay.shared::GameplayStateData" &&
                        r + 2 < code_end && data[r] == 0xD0 && data[r + 1] == 0x66) {
                        r += 2;
                        uint32_t mn_obj = 0, mn_fn = 0, argc = 0;
                        if (read_u30(data, code_end, r, mn_obj) &&
                            mn_obj < mns.size() && mns[mn_obj] == "objectives" &&
                            r < code_end && data[r] == 0x46) {
                            ++r;
                            if (read_u30(data, code_end, r, mn_fn) &&
                                read_u30(data, code_end, r, argc) &&
                                argc == 1 &&
                                mn_fn < mns.size() &&
                                mns[mn_fn] == "GetAspirationObjectiveInfos") {
                                // Replace exact range [q, r) with pushnull (0x20) + nop (0x02) padding.
                                doabc2_payload[q] = 0x20;
                                for (size_t z = q + 1; z < r; ++z) doabc2_payload[z] = 0x02;
                                return 1;
                            }
                        }
                    }
                }
                ++q;
            }
            return 0;
        }
        p += clen;
        if (!read_u30(data, size, p, ec)) return 0;
        for (uint32_t j = 0; j < ec; ++j) {
            for (int f = 0; f < 5; ++f) {
                if (!read_u30(data, size, p, tmp)) return 0;
            }
        }
        if (!skip_traits(data, size, p)) return 0;
    }
    return 0;
}

uint32_t patch_comm_mgr_unknown_widget_guard(std::vector<uint8_t>& doabc2_payload) {
    if (doabc2_payload.size() < 16) return 0;
    size_t abc_start = 4;
    while (abc_start < doabc2_payload.size() && doabc2_payload[abc_start] != 0) ++abc_start;
    if (abc_start >= doabc2_payload.size()) return 0;
    ++abc_start;

    const uint8_t* data = doabc2_payload.data();
    const size_t size = doabc2_payload.size();
    size_t p = abc_start + 4;
    uint32_t cnt = 0, tmp = 0;

    for (int t = 0; t < 2; ++t) {
        if (!read_u30(data, size, p, cnt)) return 0;
        for (uint32_t i = 1; i < cnt; ++i) { if (!read_u30(data, size, p, tmp)) return 0; }
    }
    if (!read_u30(data, size, p, cnt)) return 0;
    if (cnt > 1) p += static_cast<size_t>(cnt - 1) * 8u;
    if (p > size) return 0;

    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<std::string> strs;
    strs.reserve(cnt);
    strs.emplace_back();
    for (uint32_t i = 1; i < cnt; ++i) {
        uint32_t slen = 0;
        if (!read_u30(data, size, p, slen) || p + slen > size) return 0;
        strs.emplace_back(reinterpret_cast<const char*>(data + p), slen);
        p += slen;
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<uint32_t> ns_str;
    ns_str.reserve(cnt);
    ns_str.push_back(0);
    for (uint32_t i = 1; i < cnt; ++i) {
        if (p >= size) return 0;
        ++p;
        uint32_t si = 0;
        if (!read_u30(data, size, p, si)) return 0;
        ns_str.push_back(si);
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 1; i < cnt; ++i) {
        uint32_t sc = 0;
        if (!read_u30(data, size, p, sc)) return 0;
        for (uint32_t j = 0; j < sc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<std::string> mns;
    mns.reserve(cnt);
    mns.emplace_back();
    for (uint32_t i = 1; i < cnt; ++i) {
        if (p >= size) return 0;
        const uint8_t k = data[p++];
        if (k == 0x07 || k == 0x0D) {
            uint32_t nsi = 0, ni = 0;
            if (!read_u30(data, size, p, nsi) || !read_u30(data, size, p, ni)) return 0;
            const std::string& ns = (nsi < ns_str.size() && ns_str[nsi] < strs.size()) ? strs[ns_str[nsi]] : std::string{};
            const std::string& nm = (ni < strs.size()) ? strs[ni] : std::string{};
            mns.push_back(ns.empty() ? nm : (ns + "::" + nm));
        } else if (k == 0x0F || k == 0x10) {
            uint32_t ni = 0;
            if (!read_u30(data, size, p, ni)) return 0;
            mns.push_back((ni < strs.size()) ? strs[ni] : std::string{});
        } else if (k == 0x11 || k == 0x12) {
            mns.emplace_back();
        } else if (k == 0x09 || k == 0x0E) {
            uint32_t ni = 0, nss = 0;
            if (!read_u30(data, size, p, ni) || !read_u30(data, size, p, nss)) return 0;
            mns.push_back((ni < strs.size()) ? strs[ni] : std::string{});
        } else if (k == 0x1B || k == 0x1C) {
            if (!read_u30(data, size, p, tmp)) return 0;
            mns.emplace_back();
        } else if (k == 0x1D) {
            uint32_t mi = 0, tc = 0;
            if (!read_u30(data, size, p, mi) || !read_u30(data, size, p, tc)) return 0;
            for (uint32_t j = 0; j < tc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
            mns.emplace_back();
        } else {
            return 0;
        }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t pc = 0;
        if (!read_u30(data, size, p, pc) || !read_u30(data, size, p, tmp)) return 0;
        for (uint32_t j = 0; j < pc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
        if (!read_u30(data, size, p, tmp) || p >= size) return 0;
        const uint8_t fl = data[p++];
        if ((fl & 0x08u) != 0) {
            uint32_t oc = 0;
            if (!read_u30(data, size, p, oc)) return 0;
            for (uint32_t j = 0; j < oc; ++j) { if (!read_u30(data, size, p, tmp) || p >= size) return 0; ++p; }
        }
        if ((fl & 0x80u) != 0) {
            for (uint32_t j = 0; j < pc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
        }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t ic = 0;
        if (!read_u30(data, size, p, tmp) || !read_u30(data, size, p, ic)) return 0;
        for (uint32_t j = 0; j < ic; ++j) {
            if (!read_u30(data, size, p, tmp) || !read_u30(data, size, p, tmp)) return 0;
        }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    uint32_t comm_cls_idx = UINT32_MAX;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t nm = 0, sn = 0, ic = 0, iinit = 0;
        if (!read_u30(data, size, p, nm) || !read_u30(data, size, p, sn) || p >= size) return 0;
        const uint8_t fl = data[p++];
        if ((fl & 0x08u) != 0 && !read_u30(data, size, p, tmp)) return 0;
        if (!read_u30(data, size, p, ic)) return 0;
        for (uint32_t j = 0; j < ic; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
        if (!read_u30(data, size, p, iinit) || !skip_traits(data, size, p)) return 0;
        if (nm < mns.size() && mns[nm] == "olympus.io::CommunicationManager") {
            comm_cls_idx = i;
        }
    }
    if (comm_cls_idx == UINT32_MAX) return 0;

    uint32_t target_method = UINT32_MAX;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t cinit = 0, tc = 0;
        if (!read_u30(data, size, p, cinit) || !read_u30(data, size, p, tc)) return 0;
        for (uint32_t t = 0; t < tc; ++t) {
            uint32_t tnm = 0;
            if (!read_u30(data, size, p, tnm) || p >= size) return 0;
            const uint8_t kd = data[p++];
            const uint8_t k = kd & 0x0Fu;
            uint32_t a = 0, b = 0, c = 0;
            if (k == 0 || k == 6) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b) || !read_u30(data, size, p, c)) return 0;
                if (c != 0) { if (p >= size) return 0; ++p; }
            } else if (k == 1 || k == 2 || k == 3) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b)) return 0;
                if (i == comm_cls_idx && tnm < mns.size() && mns[tnm] == "AddMessageListener") {
                    target_method = b;
                }
            } else if (k == 4 || k == 5) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b)) return 0;
            } else {
                return 0;
            }
            if (((kd >> 4) & 0x04u) != 0) {
                uint32_t mc = 0;
                if (!read_u30(data, size, p, mc)) return 0;
                for (uint32_t m = 0; m < mc; ++m) { if (!read_u30(data, size, p, a)) return 0; }
            }
        }
    }
    if (target_method == UINT32_MAX) return 0;

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        if (!read_u30(data, size, p, tmp) || !skip_traits(data, size, p)) return 0;
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t mi = 0, clen = 0, ec = 0;
        if (!read_u30(data, size, p, mi)) return 0;
        for (int s = 0; s < 4; ++s) { if (!read_u30(data, size, p, tmp)) return 0; }
        if (!read_u30(data, size, p, clen) || p + clen > size) return 0;
        if (mi == target_method) {
            const size_t code_end = p + clen;
            // Match: pushstring "UNKNOWN", ifne +2 (14 02 00 00), pushfalse (27), returnvalue (48)
            for (size_t q = p; q + 8 <= code_end; ++q) {
                if (data[q] == 0x2C) {
                    size_t r = q + 1;
                    uint32_t si = 0;
                    if (read_u30(data, code_end, r, si) && si < strs.size() && strs[si] == "UNKNOWN" &&
                        r + 6 <= code_end && data[r] == 0x14 && data[r + 4] == 0x27 && data[r + 5] == 0x48) {
                        // Drop both operands of `ifne` (pop; pop) and nop out `pushfalse; returnvalue`.
                        doabc2_payload[r + 0] = 0x29; // pop
                        doabc2_payload[r + 1] = 0x29; // pop
                        doabc2_payload[r + 2] = 0x02; // nop
                        doabc2_payload[r + 3] = 0x02; // nop
                        doabc2_payload[r + 4] = 0x02; // nop
                        doabc2_payload[r + 5] = 0x02; // nop
                        return 1;
                    }
                }
            }
            return 0;
        }
        p += clen;
        if (!read_u30(data, size, p, ec)) return 0;
        for (uint32_t j = 0; j < ec; ++j) {
            for (int f = 0; f < 5; ++f) { if (!read_u30(data, size, p, tmp)) return 0; }
        }
        if (!skip_traits(data, size, p)) return 0;
    }
    return 0;
}

uint32_t patch_highlight_extension_guard(std::vector<uint8_t>& doabc2_payload) {
    if (doabc2_payload.size() < 16) return 0;
    size_t abc_start = 4;
    while (abc_start < doabc2_payload.size() && doabc2_payload[abc_start] != 0) ++abc_start;
    if (abc_start >= doabc2_payload.size()) return 0;
    ++abc_start;

    const uint8_t* data = doabc2_payload.data();
    const size_t size = doabc2_payload.size();
    size_t p = abc_start + 4;
    uint32_t cnt = 0, tmp = 0;

    for (int t = 0; t < 2; ++t) {
        if (!read_u30(data, size, p, cnt)) return 0;
        for (uint32_t i = 1; i < cnt; ++i) { if (!read_u30(data, size, p, tmp)) return 0; }
    }
    if (!read_u30(data, size, p, cnt)) return 0;
    if (cnt > 1) p += static_cast<size_t>(cnt - 1) * 8u;
    if (p > size) return 0;

    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<std::string> strs;
    strs.reserve(cnt);
    strs.emplace_back();
    for (uint32_t i = 1; i < cnt; ++i) {
        uint32_t slen = 0;
        if (!read_u30(data, size, p, slen) || p + slen > size) return 0;
        strs.emplace_back(reinterpret_cast<const char*>(data + p), slen);
        p += slen;
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<uint32_t> ns_str;
    ns_str.reserve(cnt);
    ns_str.push_back(0);
    for (uint32_t i = 1; i < cnt; ++i) {
        if (p >= size) return 0;
        ++p;
        uint32_t si = 0;
        if (!read_u30(data, size, p, si)) return 0;
        ns_str.push_back(si);
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 1; i < cnt; ++i) {
        uint32_t sc = 0;
        if (!read_u30(data, size, p, sc)) return 0;
        for (uint32_t j = 0; j < sc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<std::string> mns;
    mns.reserve(cnt);
    mns.emplace_back();
    for (uint32_t i = 1; i < cnt; ++i) {
        if (p >= size) return 0;
        const uint8_t k = data[p++];
        if (k == 0x07 || k == 0x0D) {
            uint32_t nsi = 0, ni = 0;
            if (!read_u30(data, size, p, nsi) || !read_u30(data, size, p, ni)) return 0;
            const std::string& ns = (nsi < ns_str.size() && ns_str[nsi] < strs.size()) ? strs[ns_str[nsi]] : std::string{};
            const std::string& nm = (ni < strs.size()) ? strs[ni] : std::string{};
            mns.push_back(ns.empty() ? nm : (ns + "::" + nm));
        } else if (k == 0x0F || k == 0x10) {
            uint32_t ni = 0;
            if (!read_u30(data, size, p, ni)) return 0;
            mns.push_back((ni < strs.size()) ? strs[ni] : std::string{});
        } else if (k == 0x11 || k == 0x12) {
            mns.emplace_back();
        } else if (k == 0x09 || k == 0x0E) {
            uint32_t ni = 0, nss = 0;
            if (!read_u30(data, size, p, ni) || !read_u30(data, size, p, nss)) return 0;
            mns.push_back((ni < strs.size()) ? strs[ni] : std::string{});
        } else if (k == 0x1B || k == 0x1C) {
            if (!read_u30(data, size, p, tmp)) return 0;
            mns.emplace_back();
        } else if (k == 0x1D) {
            uint32_t mi = 0, tc = 0;
            if (!read_u30(data, size, p, mi) || !read_u30(data, size, p, tc)) return 0;
            for (uint32_t j = 0; j < tc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
            mns.emplace_back();
        } else {
            return 0;
        }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t pc = 0;
        if (!read_u30(data, size, p, pc) || !read_u30(data, size, p, tmp)) return 0;
        for (uint32_t j = 0; j < pc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
        if (!read_u30(data, size, p, tmp) || p >= size) return 0;
        const uint8_t fl = data[p++];
        if ((fl & 0x08u) != 0) {
            uint32_t oc = 0;
            if (!read_u30(data, size, p, oc)) return 0;
            for (uint32_t j = 0; j < oc; ++j) { if (!read_u30(data, size, p, tmp) || p >= size) return 0; ++p; }
        }
        if ((fl & 0x80u) != 0) {
            for (uint32_t j = 0; j < pc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
        }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t ic = 0;
        if (!read_u30(data, size, p, tmp) || !read_u30(data, size, p, ic)) return 0;
        for (uint32_t j = 0; j < ic; ++j) {
            if (!read_u30(data, size, p, tmp) || !read_u30(data, size, p, tmp)) return 0;
        }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    uint32_t hl_cls_idx = UINT32_MAX;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t nm = 0, sn = 0, ic = 0, iinit = 0;
        if (!read_u30(data, size, p, nm) || !read_u30(data, size, p, sn) || p >= size) return 0;
        const uint8_t fl = data[p++];
        if ((fl & 0x08u) != 0 && !read_u30(data, size, p, tmp)) return 0;
        if (!read_u30(data, size, p, ic)) return 0;
        for (uint32_t j = 0; j < ic; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
        if (!read_u30(data, size, p, iinit) || !skip_traits(data, size, p)) return 0;
        if (nm < mns.size() && mns[nm] == "olympus.extensions::HighlightExtension") {
            hl_cls_idx = i;
        }
    }
    if (hl_cls_idx == UINT32_MAX) return 0;

    uint32_t target_method = UINT32_MAX;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t cinit = 0, tc = 0;
        if (!read_u30(data, size, p, cinit) || !read_u30(data, size, p, tc)) return 0;
        for (uint32_t t = 0; t < tc; ++t) {
            uint32_t tnm = 0;
            if (!read_u30(data, size, p, tnm) || p >= size) return 0;
            const uint8_t kd = data[p++];
            const uint8_t k = kd & 0x0Fu;
            uint32_t a = 0, b = 0, c = 0;
            if (k == 0 || k == 6) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b) || !read_u30(data, size, p, c)) return 0;
                if (c != 0) { if (p >= size) return 0; ++p; }
            } else if (k == 1 || k == 2 || k == 3) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b)) return 0;
                if (i == hl_cls_idx && tnm < mns.size() &&
                    mns[tnm].find("FindControllerHighlight") != std::string::npos) {
                    target_method = b;
                }
            } else if (k == 4 || k == 5) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b)) return 0;
            } else {
                return 0;
            }
            if (((kd >> 4) & 0x04u) != 0) {
                uint32_t mc = 0;
                if (!read_u30(data, size, p, mc)) return 0;
                for (uint32_t m = 0; m < mc; ++m) { if (!read_u30(data, size, p, a)) return 0; }
            }
        }
    }
    if (target_method == UINT32_MAX) return 0;

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        if (!read_u30(data, size, p, tmp) || !skip_traits(data, size, p)) return 0;
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t mi = 0, clen = 0, ec = 0;
        if (!read_u30(data, size, p, mi)) return 0;
        for (int s = 0; s < 4; ++s) { if (!read_u30(data, size, p, tmp)) return 0; }
        if (!read_u30(data, size, p, clen) || p + clen > size) return 0;
        if (mi == target_method && clen >= 4 && data[p] == 0xD0 && data[p + 1] == 0x30) {
            // Immediate `return null;` (same length, zero offset shifts).
            doabc2_payload[p + 2] = 0x20; // pushnull
            doabc2_payload[p + 3] = 0x48; // returnvalue
            return 1;
        }
        p += clen;
        if (!read_u30(data, size, p, ec)) return 0;
        for (uint32_t j = 0; j < ec; ++j) {
            for (int f = 0; f < 5; ++f) { if (!read_u30(data, size, p, tmp)) return 0; }
        }
        if (!skip_traits(data, size, p)) return 0;
    }
    return 0;
}

uint32_t patch_motive_panel_fixed_vector_guard(std::vector<uint8_t>& doabc2_payload) {
    if (doabc2_payload.size() < 16) return 0;
    size_t abc_start = 4;
    while (abc_start < doabc2_payload.size() && doabc2_payload[abc_start] != 0) ++abc_start;
    if (abc_start >= doabc2_payload.size()) return 0;
    ++abc_start;

    const uint8_t* data = doabc2_payload.data();
    const size_t size = doabc2_payload.size();
    size_t p = abc_start + 4;
    uint32_t cnt = 0, tmp = 0;

    for (int t = 0; t < 2; ++t) {
        if (!read_u30(data, size, p, cnt)) return 0;
        for (uint32_t i = 1; i < cnt; ++i) { if (!read_u30(data, size, p, tmp)) return 0; }
    }
    if (!read_u30(data, size, p, cnt)) return 0;
    if (cnt > 1) p += static_cast<size_t>(cnt - 1) * 8u;
    if (p > size) return 0;

    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<std::string> strs;
    strs.reserve(cnt);
    strs.emplace_back();
    for (uint32_t i = 1; i < cnt; ++i) {
        uint32_t slen = 0;
        if (!read_u30(data, size, p, slen) || p + slen > size) return 0;
        strs.emplace_back(reinterpret_cast<const char*>(data + p), slen);
        p += slen;
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<uint32_t> ns_str;
    ns_str.reserve(cnt);
    ns_str.push_back(0);
    for (uint32_t i = 1; i < cnt; ++i) {
        if (p >= size) return 0;
        ++p;
        uint32_t si = 0;
        if (!read_u30(data, size, p, si)) return 0;
        ns_str.push_back(si);
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 1; i < cnt; ++i) {
        uint32_t sc = 0;
        if (!read_u30(data, size, p, sc)) return 0;
        for (uint32_t j = 0; j < sc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<std::string> mns;
    mns.reserve(cnt);
    mns.emplace_back();
    for (uint32_t i = 1; i < cnt; ++i) {
        if (p >= size) return 0;
        const uint8_t k = data[p++];
        if (k == 0x07 || k == 0x0D) {
            uint32_t nsi = 0, ni = 0;
            if (!read_u30(data, size, p, nsi) || !read_u30(data, size, p, ni)) return 0;
            const std::string& ns = (nsi < ns_str.size() && ns_str[nsi] < strs.size()) ? strs[ns_str[nsi]] : std::string{};
            const std::string& nm = (ni < strs.size()) ? strs[ni] : std::string{};
            mns.push_back(ns.empty() ? nm : (ns + "::" + nm));
        } else if (k == 0x0F || k == 0x10) {
            uint32_t ni = 0;
            if (!read_u30(data, size, p, ni)) return 0;
            mns.push_back((ni < strs.size()) ? strs[ni] : std::string{});
        } else if (k == 0x11 || k == 0x12) {
            mns.emplace_back();
        } else if (k == 0x09 || k == 0x0E) {
            uint32_t ni = 0, nss = 0;
            if (!read_u30(data, size, p, ni) || !read_u30(data, size, p, nss)) return 0;
            mns.push_back((ni < strs.size()) ? strs[ni] : std::string{});
        } else if (k == 0x1B || k == 0x1C) {
            if (!read_u30(data, size, p, tmp)) return 0;
            mns.emplace_back();
        } else if (k == 0x1D) {
            uint32_t mi = 0, tc = 0;
            if (!read_u30(data, size, p, mi) || !read_u30(data, size, p, tc)) return 0;
            for (uint32_t j = 0; j < tc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
            mns.emplace_back();
        } else {
            return 0;
        }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t pc = 0;
        if (!read_u30(data, size, p, pc) || !read_u30(data, size, p, tmp)) return 0;
        for (uint32_t j = 0; j < pc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
        if (!read_u30(data, size, p, tmp) || p >= size) return 0;
        const uint8_t fl = data[p++];
        if ((fl & 0x08u) != 0) {
            uint32_t oc = 0;
            if (!read_u30(data, size, p, oc)) return 0;
            for (uint32_t j = 0; j < oc; ++j) { if (!read_u30(data, size, p, tmp) || p >= size) return 0; ++p; }
        }
        if ((fl & 0x80u) != 0) {
            for (uint32_t j = 0; j < pc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
        }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t ic = 0;
        if (!read_u30(data, size, p, tmp) || !read_u30(data, size, p, ic)) return 0;
        for (uint32_t j = 0; j < ic; ++j) {
            if (!read_u30(data, size, p, tmp) || !read_u30(data, size, p, tmp)) return 0;
        }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    uint32_t target_method = UINT32_MAX;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t nm = 0, sn = 0, ic = 0, iinit = 0;
        if (!read_u30(data, size, p, nm) || !read_u30(data, size, p, sn) || p >= size) return 0;
        const uint8_t fl = data[p++];
        if ((fl & 0x08u) != 0 && !read_u30(data, size, p, tmp)) return 0;
        if (!read_u30(data, size, p, ic)) return 0;
        for (uint32_t j = 0; j < ic; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
        if (!read_u30(data, size, p, iinit)) return 0;
        const bool is_target = (nm < mns.size() &&
            mns[nm] == "widgets.Gameplay.SimInfoHUD.MotivePanel::SimInfoMotivePanelContent");
        uint32_t tc = 0;
        if (!read_u30(data, size, p, tc)) return 0;
        for (uint32_t t = 0; t < tc; ++t) {
            uint32_t tnm = 0;
            if (!read_u30(data, size, p, tnm) || p >= size) return 0;
            const uint8_t kd = data[p++];
            const uint8_t k = kd & 0x0Fu;
            uint32_t a = 0, b = 0, c = 0;
            if (k == 0 || k == 6) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b) || !read_u30(data, size, p, c)) return 0;
                if (c != 0) { if (p >= size) return 0; ++p; }
            } else if (k == 1 || k == 2 || k == 3) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b)) return 0;
                if (is_target && tnm < mns.size() && mns[tnm] == "RestartCommodityContainers") {
                    target_method = b;
                }
            } else if (k == 4 || k == 5) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b)) return 0;
            } else {
                return 0;
            }
            if (((kd >> 4) & 0x04u) != 0) {
                uint32_t mc = 0;
                if (!read_u30(data, size, p, mc)) return 0;
                for (uint32_t m = 0; m < mc; ++m) { if (!read_u30(data, size, p, a)) return 0; }
            }
        }
    }
    if (target_method == UINT32_MAX) return 0;

    for (uint32_t i = 0; i < cnt; ++i) {
        if (!read_u30(data, size, p, tmp) || !skip_traits(data, size, p)) return 0;
    }
    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        if (!read_u30(data, size, p, tmp) || !skip_traits(data, size, p)) return 0;
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t mi = 0, clen = 0, ec = 0;
        if (!read_u30(data, size, p, mi)) return 0;
        for (int s = 0; s < 4; ++s) { if (!read_u30(data, size, p, tmp)) return 0; }
        if (!read_u30(data, size, p, clen) || p + clen > size) return 0;
        if (mi == target_method) {
            uint32_t patched = 0;
            const size_t code_end = p + clen;
            for (size_t q = p; q + 3 < code_end; ++q) {
                if (data[q] == 0x26 && data[q + 1] == 0x61) { // pushtrue; setproperty
                    size_t r = q + 2;
                    uint32_t mn = 0;
                    if (read_u30(data, code_end, r, mn) && mn < mns.size() && mns[mn] == "fixed") {
                        doabc2_payload[q] = 0x27; // pushfalse
                        ++patched;
                    }
                }
            }
            return patched;
        }
        p += clen;
        if (!read_u30(data, size, p, ec)) return 0;
        for (uint32_t j = 0; j < ec; ++j) {
            for (int f = 0; f < 5; ++f) { if (!read_u30(data, size, p, tmp)) return 0; }
        }
        if (!skip_traits(data, size, p)) return 0;
    }
    return 0;
}

uint32_t patch_recovery_panel_guard(std::vector<uint8_t>& doabc2_payload) {
    if (doabc2_payload.size() < 16) return 0;
    size_t abc_start = 4;
    while (abc_start < doabc2_payload.size() && doabc2_payload[abc_start] != 0) ++abc_start;
    if (abc_start >= doabc2_payload.size()) return 0;
    ++abc_start;

    const uint8_t* data = doabc2_payload.data();
    const size_t size = doabc2_payload.size();
    size_t p = abc_start + 4;
    uint32_t cnt = 0, tmp = 0;

    for (int t = 0; t < 2; ++t) {
        if (!read_u30(data, size, p, cnt)) return 0;
        for (uint32_t i = 1; i < cnt; ++i) { if (!read_u30(data, size, p, tmp)) return 0; }
    }
    if (!read_u30(data, size, p, cnt)) return 0;
    if (cnt > 1) p += static_cast<size_t>(cnt - 1) * 8u;
    if (p > size) return 0;

    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<std::string> strs;
    strs.reserve(cnt);
    strs.emplace_back();
    for (uint32_t i = 1; i < cnt; ++i) {
        uint32_t slen = 0;
        if (!read_u30(data, size, p, slen) || p + slen > size) return 0;
        strs.emplace_back(reinterpret_cast<const char*>(data + p), slen);
        p += slen;
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<uint32_t> ns_str;
    ns_str.reserve(cnt);
    ns_str.push_back(0);
    for (uint32_t i = 1; i < cnt; ++i) {
        if (p >= size) return 0;
        ++p;
        uint32_t si = 0;
        if (!read_u30(data, size, p, si)) return 0;
        ns_str.push_back(si);
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 1; i < cnt; ++i) {
        uint32_t sc = 0;
        if (!read_u30(data, size, p, sc)) return 0;
        for (uint32_t j = 0; j < sc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    std::vector<std::string> mns;
    mns.reserve(cnt);
    mns.emplace_back();
    for (uint32_t i = 1; i < cnt; ++i) {
        if (p >= size) return 0;
        const uint8_t k = data[p++];
        if (k == 0x07 || k == 0x0D) {
            uint32_t nsi = 0, ni = 0;
            if (!read_u30(data, size, p, nsi) || !read_u30(data, size, p, ni)) return 0;
            const std::string& ns = (nsi < ns_str.size() && ns_str[nsi] < strs.size()) ? strs[ns_str[nsi]] : std::string{};
            const std::string& nm = (ni < strs.size()) ? strs[ni] : std::string{};
            mns.push_back(ns.empty() ? nm : (ns + "::" + nm));
        } else if (k == 0x0F || k == 0x10) {
            uint32_t ni = 0;
            if (!read_u30(data, size, p, ni)) return 0;
            mns.push_back((ni < strs.size()) ? strs[ni] : std::string{});
        } else if (k == 0x11 || k == 0x12) {
            mns.emplace_back();
        } else if (k == 0x09 || k == 0x0E) {
            uint32_t ni = 0, nss = 0;
            if (!read_u30(data, size, p, ni) || !read_u30(data, size, p, nss)) return 0;
            mns.push_back((ni < strs.size()) ? strs[ni] : std::string{});
        } else if (k == 0x1B || k == 0x1C) {
            if (!read_u30(data, size, p, tmp)) return 0;
            mns.emplace_back();
        } else if (k == 0x1D) {
            uint32_t mi = 0, tc = 0;
            if (!read_u30(data, size, p, mi) || !read_u30(data, size, p, tc)) return 0;
            for (uint32_t j = 0; j < tc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
            mns.emplace_back();
        } else {
            return 0;
        }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t pc = 0;
        if (!read_u30(data, size, p, pc) || !read_u30(data, size, p, tmp)) return 0;
        for (uint32_t j = 0; j < pc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
        if (!read_u30(data, size, p, tmp) || p >= size) return 0;
        const uint8_t fl = data[p++];
        if ((fl & 0x08u) != 0) {
            uint32_t oc = 0;
            if (!read_u30(data, size, p, oc)) return 0;
            for (uint32_t j = 0; j < oc; ++j) { if (!read_u30(data, size, p, tmp) || p >= size) return 0; ++p; }
        }
        if ((fl & 0x80u) != 0) {
            for (uint32_t j = 0; j < pc; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
        }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t ic = 0;
        if (!read_u30(data, size, p, tmp) || !read_u30(data, size, p, ic)) return 0;
        for (uint32_t j = 0; j < ic; ++j) {
            if (!read_u30(data, size, p, tmp) || !read_u30(data, size, p, tmp)) return 0;
        }
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    uint32_t target_method = UINT32_MAX;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t nm = 0, sn = 0, ic = 0, iinit = 0;
        if (!read_u30(data, size, p, nm) || !read_u30(data, size, p, sn) || p >= size) return 0;
        const uint8_t fl = data[p++];
        if ((fl & 0x08u) != 0 && !read_u30(data, size, p, tmp)) return 0;
        if (!read_u30(data, size, p, ic)) return 0;
        for (uint32_t j = 0; j < ic; ++j) { if (!read_u30(data, size, p, tmp)) return 0; }
        if (!read_u30(data, size, p, iinit)) return 0;
        const bool is_target = (nm < mns.size() &&
            mns[nm] == "widgets.General.SaveLoadMenu.controls::RecoveryPanel");
        uint32_t tc = 0;
        if (!read_u30(data, size, p, tc)) return 0;
        for (uint32_t t = 0; t < tc; ++t) {
            uint32_t tnm = 0;
            if (!read_u30(data, size, p, tnm) || p >= size) return 0;
            const uint8_t kd = data[p++];
            const uint8_t k = kd & 0x0Fu;
            uint32_t a = 0, b = 0, c = 0;
            if (k == 0 || k == 6) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b) || !read_u30(data, size, p, c)) return 0;
                if (c != 0) { if (p >= size) return 0; ++p; }
            } else if (k == 1 || k == 2 || k == 3) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b)) return 0;
                if (is_target && tnm < mns.size() &&
                    mns[tnm].find("ConfigUI") != std::string::npos) {
                    target_method = b;
                }
            } else if (k == 4 || k == 5) {
                if (!read_u30(data, size, p, a) || !read_u30(data, size, p, b)) return 0;
            } else {
                return 0;
            }
            if (((kd >> 4) & 0x04u) != 0) {
                uint32_t mc = 0;
                if (!read_u30(data, size, p, mc)) return 0;
                for (uint32_t m = 0; m < mc; ++m) { if (!read_u30(data, size, p, a)) return 0; }
            }
        }
    }
    if (target_method == UINT32_MAX) return 0;

    for (uint32_t i = 0; i < cnt; ++i) {
        if (!read_u30(data, size, p, tmp) || !skip_traits(data, size, p)) return 0;
    }
    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        if (!read_u30(data, size, p, tmp) || !skip_traits(data, size, p)) return 0;
    }

    if (!read_u30(data, size, p, cnt)) return 0;
    for (uint32_t i = 0; i < cnt; ++i) {
        uint32_t mi = 0, clen = 0, ec = 0;
        if (!read_u30(data, size, p, mi)) return 0;
        for (int s = 0; s < 4; ++s) { if (!read_u30(data, size, p, tmp)) return 0; }
        if (!read_u30(data, size, p, clen) || p + clen > size) return 0;
        if (mi == target_method) {
            const size_t code_end = p + clen;
            for (size_t q = p; q + 3 < code_end; ++q) {
                if (data[q] == 0xD0 && data[q + 1] == 0x66) {
                    size_t r = q + 2;
                    uint32_t mn = 0;
                    if (read_u30(data, code_end, r, mn) && mn < mns.size() && mns[mn] == "btnCancel") {
                        // Return cleanly before dereferencing null btnCancel / mcHelpComponent.
                        doabc2_payload[q] = 0x47; // returnvoid
                        return 1;
                    }
                }
            }
            return 0;
        }
        p += clen;
        if (!read_u30(data, size, p, ec)) return 0;
        for (uint32_t j = 0; j < ec; ++j) {
            for (int f = 0; f < 5; ++f) { if (!read_u30(data, size, p, tmp)) return 0; }
        }
        if (!skip_traits(data, size, p)) return 0;
    }
    return 0;
}

} // namespace opents4::gfx
