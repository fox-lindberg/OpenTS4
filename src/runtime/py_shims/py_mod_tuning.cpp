// src/runtime/py_shims/py_mod_tuning.cpp
//
// Clean-room C++20 implementation of the `_tuning` C-extension module.
// Parses The Sims 4's binary combined tuning (`DATA` v0x0101 SimData format
// containing PackedXmlDocument / PackedXmlNode / PackedXmlAttribute tables)
// and exposes an ElementTree-compatible view matching the public contract:
//   - is_binary_merged_tuning(data) -> bool
//   - BinaryTuning(data)            -> .root (BinaryTuningElement)
//   - BinaryTuningElement           -> .tag, .text, .get(), .items(), __iter__()
//   - BinaryTuningElementIterator   -> iterates child BinaryTuningElements

#include "runtime/py_shims/py_shims.hpp"

#ifdef OPENTS4_ENABLE_PYTHON37

#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace opents4::runtime::py_shims {

namespace {

constexpr int32_t kNullRelOffset = std::numeric_limits<int32_t>::min();
constexpr uint32_t kPackedXmlDocRowSize = 20u;
constexpr uint32_t kTableInfoStride = 28u;

int32_t read_i32_le(const uint8_t* p) noexcept {
    int32_t v = 0;
    std::memcpy(&v, p, sizeof(v));
    return v;
}

uint32_t read_u32_le(const uint8_t* p) noexcept {
    uint32_t v = 0;
    std::memcpy(&v, p, sizeof(v));
    return v;
}

// Parsed header view over a `DATA` v0x0101 PackedXmlDocument buffer.
struct PackedXmlDoc {
    std::vector<uint8_t> bytes;
    size_t first_element_abs = 0;
    size_t root_element_abs = 0;
    size_t str_table_abs = 0;
    uint32_t str_table_count = 0;
    bool valid = false;

    bool parse(const uint8_t* data, size_t size, std::string& error) {
        if (!data || size < 24u || std::memcmp(data, "DATA", 4) != 0) {
            error = "Buffer does not begin with DATA magic";
            return false;
        }
        const uint32_t version = read_u32_le(data + 4);
        if (version != 0x0101u) {
            error = "Unsupported binary tuning DATA version";
            return false;
        }
        const int32_t table_data_off = read_i32_le(data + 8);
        const uint32_t table_data_cnt = read_u32_le(data + 12);
        if (table_data_off < 0 || table_data_cnt == 0) {
            error = "Invalid table header in binary tuning";
            return false;
        }
        const size_t td_abs = 8u + static_cast<size_t>(table_data_off);
        if (td_abs + kTableInfoStride > size) {
            error = "Truncated TableInfo in binary tuning";
            return false;
        }
        // Table[0] ('documents') holds the single PackedXmlDocument row.
        const uint32_t row_size = read_u32_le(data + td_abs + 16);
        const int32_t row_off = read_i32_le(data + td_abs + 20);
        const uint32_t row_cnt = read_u32_le(data + td_abs + 24);
        if (row_cnt == 0 || row_size < kPackedXmlDocRowSize || row_off == kNullRelOffset) {
            error = "Invalid documents table in binary tuning";
            return false;
        }
        const int64_t doc_abs_s = static_cast<int64_t>(td_abs + 20u) + static_cast<int64_t>(row_off);
        if (doc_abs_s < 0 || static_cast<size_t>(doc_abs_s) + kPackedXmlDocRowSize > size) {
            error = "documents row out of bounds in binary tuning";
            return false;
        }
        const size_t doc_abs = static_cast<size_t>(doc_abs_s);

        const int32_t first_el_rel = read_i32_le(data + doc_abs);
        const int32_t top_el_rel = read_i32_le(data + doc_abs + 4);
        const int32_t st_rel = read_i32_le(data + doc_abs + 12);
        const uint32_t st_cnt = read_u32_le(data + doc_abs + 16);

        const int64_t first_abs_s = static_cast<int64_t>(doc_abs) + static_cast<int64_t>(first_el_rel);
        const int64_t root_abs_s = static_cast<int64_t>(doc_abs + 4u) + static_cast<int64_t>(top_el_rel);
        const int64_t st_abs_s = static_cast<int64_t>(doc_abs + 12u) + static_cast<int64_t>(st_rel);
        if (first_abs_s < 0 || static_cast<size_t>(first_abs_s) >= size ||
            root_abs_s < 0 || static_cast<size_t>(root_abs_s) + 12u > size ||
            st_abs_s < 0 || static_cast<size_t>(st_abs_s) + static_cast<size_t>(st_cnt) * 4u > size) {
            error = "PackedXmlDocument pointers out of bounds";
            return false;
        }

        bytes.assign(data, data + size);
        first_element_abs = static_cast<size_t>(first_abs_s);
        root_element_abs = static_cast<size_t>(root_abs_s);
        str_table_abs = static_cast<size_t>(st_abs_s);
        str_table_count = st_cnt;
        valid = true;
        return true;
    }

    // Look up a UTF-8 string by string-table index.
    const char* get_string(uint32_t idx, size_t& out_len) const noexcept {
        if (!valid || idx >= str_table_count) {
            out_len = 0;
            return nullptr;
        }
        const size_t entry_abs = str_table_abs + static_cast<size_t>(idx) * 4u;
        const int32_t rel = read_i32_le(bytes.data() + entry_abs);
        if (rel == kNullRelOffset) {
            out_len = 0;
            return nullptr;
        }
        const int64_t target_s = static_cast<int64_t>(entry_abs) + static_cast<int64_t>(rel);
        if (target_s < 0 || static_cast<size_t>(target_s) >= bytes.size()) {
            out_len = 0;
            return nullptr;
        }
        const size_t target = static_cast<size_t>(target_s);
        const char* start = reinterpret_cast<const char*>(bytes.data() + target);
        const size_t avail = bytes.size() - target;
        const void* nul = std::memchr(start, '\0', avail);
        out_len = nul ? static_cast<size_t>(static_cast<const char*>(nul) - start) : avail;
        return start;
    }

    PyObject* get_py_string(uint32_t idx) const {
        size_t len = 0;
        const char* s = get_string(idx, len);
        if (!s) {
            Py_RETURN_NONE;
        }
        return PyUnicode_FromStringAndSize(s, static_cast<Py_ssize_t>(len));
    }

    bool is_element(size_t node_abs) const noexcept {
        return node_abs >= first_element_abs && node_abs + 12u <= bytes.size();
    }

    size_t resolve_ptr_array(size_t ptr_field_abs) const noexcept {
        if (ptr_field_abs + 4u > bytes.size()) return 0;
        const int32_t rel = read_i32_le(bytes.data() + ptr_field_abs);
        if (rel == kNullRelOffset) return 0;
        const int64_t target_s = static_cast<int64_t>(ptr_field_abs) + static_cast<int64_t>(rel);
        if (target_s < 0 || static_cast<size_t>(target_s) + 4u > bytes.size()) return 0;
        return static_cast<size_t>(target_s);
    }

    size_t follow_ptr(size_t slot_abs, bool& is_end) const noexcept {
        if (slot_abs + 4u > bytes.size()) {
            is_end = true;
            return 0;
        }
        const int32_t rel = read_i32_le(bytes.data() + slot_abs);
        if (rel == kNullRelOffset) {
            is_end = true;
            return 0;
        }
        const int64_t target_s = static_cast<int64_t>(slot_abs) + static_cast<int64_t>(rel);
        if (target_s < 0 || static_cast<size_t>(target_s) >= bytes.size()) {
            is_end = true;
            return 0;
        }
        is_end = false;
        return static_cast<size_t>(target_s);
    }
};

struct PyBinaryTuning {
    PyObject_HEAD
    PackedXmlDoc* doc;
};

struct PyBinaryTuningElement {
    PyObject_HEAD
    PyBinaryTuning* owner;
    size_t node_abs;
};

struct PyBinaryTuningElementIterator {
    PyObject_HEAD
    PyBinaryTuning* owner;
    size_t array_pos;
    bool done;
};

extern PyTypeObject g_binary_tuning_type;
extern PyTypeObject g_binary_tuning_element_type;
extern PyTypeObject g_binary_tuning_iter_type;

PyObject* make_element(PyBinaryTuning* owner, size_t node_abs) {
    auto* el = PyObject_New(PyBinaryTuningElement, &g_binary_tuning_element_type);
    if (!el) return nullptr;
    Py_INCREF(owner);
    el->owner = owner;
    el->node_abs = node_abs;
    return reinterpret_cast<PyObject*>(el);
}

// --- BinaryTuning ---

void bt_dealloc(PyObject* self) {
    auto* bt = reinterpret_cast<PyBinaryTuning*>(self);
    delete bt->doc;
    bt->doc = nullptr;
    Py_TYPE(self)->tp_free(self);
}

int bt_init(PyObject* self, PyObject* args, PyObject* kwargs) {
    (void)kwargs;
    Py_buffer view{};
    if (!PyArg_ParseTuple(args, "y*", &view)) {
        return -1;
    }
    auto* doc = new PackedXmlDoc();
    std::string err;
    const bool ok = doc->parse(static_cast<const uint8_t*>(view.buf), static_cast<size_t>(view.len), err);
    PyBuffer_Release(&view);
    if (!ok) {
        delete doc;
        PyErr_SetString(PyExc_ValueError, err.c_str());
        return -1;
    }
    auto* bt = reinterpret_cast<PyBinaryTuning*>(self);
    delete bt->doc;
    bt->doc = doc;
    return 0;
}

PyObject* bt_get_root(PyObject* self, void*) {
    auto* bt = reinterpret_cast<PyBinaryTuning*>(self);
    if (!bt->doc || !bt->doc->valid) {
        Py_RETURN_NONE;
    }
    return make_element(bt, bt->doc->root_element_abs);
}

PyGetSetDef g_bt_getset[] = {
    {"root", bt_get_root, nullptr, "Root PackedXmlElement", nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr},
};

#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif

PyTypeObject g_binary_tuning_type = {
    PyVarObject_HEAD_INIT(nullptr, 0)
    "_tuning.BinaryTuning",        // tp_name
    sizeof(PyBinaryTuning),        // tp_basicsize
    0,                             // tp_itemsize
    bt_dealloc,                    // tp_dealloc
    0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    Py_TPFLAGS_DEFAULT,            // tp_flags
    "Binary tuning class.",        // tp_doc
    nullptr, nullptr, nullptr, 0, nullptr, nullptr,
    nullptr, nullptr, g_bt_getset, nullptr, nullptr, nullptr, nullptr, 0,
    bt_init,                       // tp_init
    nullptr, PyType_GenericNew,    // tp_alloc, tp_new
    nullptr,                       // tp_free
};

// --- BinaryTuningElementIterator ---

void iter_dealloc(PyObject* self) {
    auto* it = reinterpret_cast<PyBinaryTuningElementIterator*>(self);
    Py_XDECREF(it->owner);
    it->owner = nullptr;
    Py_TYPE(self)->tp_free(self);
}

PyObject* iter_self(PyObject* self) {
    Py_INCREF(self);
    return self;
}

PyObject* iter_next(PyObject* self) {
    auto* it = reinterpret_cast<PyBinaryTuningElementIterator*>(self);
    if (it->done || !it->owner || !it->owner->doc || !it->owner->doc->valid) {
        it->done = true;
        return nullptr;
    }
    const PackedXmlDoc* doc = it->owner->doc;
    while (true) {
        bool is_end = false;
        const size_t child_abs = doc->follow_ptr(it->array_pos, is_end);
        if (is_end) {
            it->done = true;
            return nullptr;
        }
        it->array_pos += 4u;
        // Skip text-only leaf nodes (exposed via element.text instead).
        if (doc->is_element(child_abs)) {
            return make_element(it->owner, child_abs);
        }
    }
}

PyTypeObject g_binary_tuning_iter_type = {
    PyVarObject_HEAD_INIT(nullptr, 0)
    "_tuning.BinaryTuningElementIterator",
    sizeof(PyBinaryTuningElementIterator),
    0,
    iter_dealloc,
    0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    Py_TPFLAGS_DEFAULT,
    "Iterates over child elements.",
    nullptr, nullptr, nullptr, 0,
    iter_self,
    iter_next,
    nullptr,
};

// --- BinaryTuningElement ---

void el_dealloc(PyObject* self) {
    auto* el = reinterpret_cast<PyBinaryTuningElement*>(self);
    Py_XDECREF(el->owner);
    el->owner = nullptr;
    Py_TYPE(self)->tp_free(self);
}

PyObject* el_get_tag(PyObject* self, void*) {
    auto* el = reinterpret_cast<PyBinaryTuningElement*>(self);
    if (!el->owner || !el->owner->doc || !el->owner->doc->valid) {
        Py_RETURN_NONE;
    }
    const PackedXmlDoc* doc = el->owner->doc;
    const uint32_t tag_idx = read_u32_le(doc->bytes.data() + el->node_abs);
    return doc->get_py_string(tag_idx);
}

PyObject* el_get_text(PyObject* self, void*) {
    auto* el = reinterpret_cast<PyBinaryTuningElement*>(self);
    if (!el->owner || !el->owner->doc || !el->owner->doc->valid) {
        Py_RETURN_NONE;
    }
    const PackedXmlDoc* doc = el->owner->doc;
    const size_t ch_arr = doc->resolve_ptr_array(el->node_abs + 8u);
    if (ch_arr == 0) {
        Py_RETURN_NONE;
    }
    bool is_end = false;
    const size_t first_child = doc->follow_ptr(ch_arr, is_end);
    if (!is_end && !doc->is_element(first_child) && first_child + 4u <= doc->bytes.size()) {
        const uint32_t txt_idx = read_u32_le(doc->bytes.data() + first_child);
        return doc->get_py_string(txt_idx);
    }
    Py_RETURN_NONE;
}

PyObject* el_get_attr(PyObject* self, PyObject* args) {
    const char* key = nullptr;
    PyObject* default_obj = Py_None;
    if (!PyArg_ParseTuple(args, "s|O", &key, &default_obj)) {
        return nullptr;
    }
    auto* el = reinterpret_cast<PyBinaryTuningElement*>(self);
    if (el->owner && el->owner->doc && el->owner->doc->valid) {
        const PackedXmlDoc* doc = el->owner->doc;
        const size_t attr_arr = doc->resolve_ptr_array(el->node_abs + 4u);
        if (attr_arr != 0) {
            const size_t key_len = std::strlen(key);
            size_t pos = attr_arr;
            while (true) {
                bool is_end = false;
                const size_t attr_abs = doc->follow_ptr(pos, is_end);
                if (is_end || attr_abs + 8u > doc->bytes.size()) break;
                pos += 4u;
                const uint32_t name_idx = read_u32_le(doc->bytes.data() + attr_abs);
                size_t nlen = 0;
                const char* nstr = doc->get_string(name_idx, nlen);
                if (nstr && nlen == key_len && std::memcmp(nstr, key, key_len) == 0) {
                    const uint32_t val_idx = read_u32_le(doc->bytes.data() + attr_abs + 4u);
                    return doc->get_py_string(val_idx);
                }
            }
        }
    }
    Py_INCREF(default_obj);
    return default_obj;
}

PyObject* el_items(PyObject* self, PyObject*) {
    auto* el = reinterpret_cast<PyBinaryTuningElement*>(self);
    PyObject* out = PyList_New(0);
    if (!out || !el->owner || !el->owner->doc || !el->owner->doc->valid) {
        return out;
    }
    const PackedXmlDoc* doc = el->owner->doc;
    const size_t attr_arr = doc->resolve_ptr_array(el->node_abs + 4u);
    if (attr_arr == 0) {
        return out;
    }
    size_t pos = attr_arr;
    while (true) {
        bool is_end = false;
        const size_t attr_abs = doc->follow_ptr(pos, is_end);
        if (is_end || attr_abs + 8u > doc->bytes.size()) break;
        pos += 4u;
        const uint32_t name_idx = read_u32_le(doc->bytes.data() + attr_abs);
        const uint32_t val_idx = read_u32_le(doc->bytes.data() + attr_abs + 4u);
        PyObject* pair = Py_BuildValue("(NN)", doc->get_py_string(name_idx), doc->get_py_string(val_idx));
        if (!pair || PyList_Append(out, pair) != 0) {
            Py_XDECREF(pair);
            Py_DECREF(out);
            return nullptr;
        }
        Py_DECREF(pair);
    }
    return out;
}

PyObject* el_iter(PyObject* self) {
    auto* el = reinterpret_cast<PyBinaryTuningElement*>(self);
    auto* it = PyObject_New(PyBinaryTuningElementIterator, &g_binary_tuning_iter_type);
    if (!it) return nullptr;
    Py_INCREF(el->owner);
    it->owner = el->owner;
    const size_t ch_arr = (el->owner && el->owner->doc && el->owner->doc->valid)
        ? el->owner->doc->resolve_ptr_array(el->node_abs + 8u)
        : 0;
    it->array_pos = ch_arr;
    it->done = (ch_arr == 0);
    return reinterpret_cast<PyObject*>(it);
}

Py_ssize_t el_len(PyObject* self) {
    auto* el = reinterpret_cast<PyBinaryTuningElement*>(self);
    if (!el->owner || !el->owner->doc || !el->owner->doc->valid) {
        return 0;
    }
    const PackedXmlDoc* doc = el->owner->doc;
    const size_t ch_arr = doc->resolve_ptr_array(el->node_abs + 8u);
    if (ch_arr == 0) {
        return 0;
    }
    Py_ssize_t count = 0;
    size_t pos = ch_arr;
    while (true) {
        bool is_end = false;
        const size_t child_abs = doc->follow_ptr(pos, is_end);
        if (is_end) break;
        pos += 4u;
        if (doc->is_element(child_abs)) {
            ++count;
        }
    }
    return count;
}

PySequenceMethods g_el_as_sequence = {
    el_len,  // sq_length
    nullptr, // sq_concat
    nullptr, // sq_repeat
    nullptr, // sq_item
    nullptr, // was_sq_slice
    nullptr, // sq_ass_item
    nullptr, // was_sq_ass_slice
    nullptr, // sq_contains
    nullptr, // sq_inplace_concat
    nullptr, // sq_inplace_repeat
};

PyMethodDef g_el_methods[] = {
    {"get", el_get_attr, METH_VARARGS, "Get attribute value by name"},
    {"items", el_items, METH_NOARGS, "Return list of (name, value) attribute pairs"},
    {nullptr, nullptr, 0, nullptr},
};

PyGetSetDef g_el_getset[] = {
    {"tag", el_get_tag, nullptr, "Element tag name", nullptr},
    {"text", el_get_text, nullptr, "Element text content", nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr},
};

PyTypeObject g_binary_tuning_element_type = {
    PyVarObject_HEAD_INIT(nullptr, 0)
    "_tuning.BinaryTuningElement",
    sizeof(PyBinaryTuningElement),
    0,
    el_dealloc,
    0,
    nullptr, // tp_getattr
    nullptr, // tp_setattr
    nullptr, // tp_as_async
    nullptr, // tp_repr
    nullptr, // tp_as_number
    &g_el_as_sequence, // tp_as_sequence
    nullptr, // tp_as_mapping
    nullptr, // tp_hash
    nullptr, // tp_call
    nullptr, // tp_str
    nullptr, // tp_getattro
    nullptr, // tp_setattro
    nullptr, // tp_as_buffer
    Py_TPFLAGS_DEFAULT,
    "Binary tuning packed XML element class.",
    nullptr, nullptr, nullptr, 0,
    el_iter,
    nullptr,
    g_el_methods, nullptr, g_el_getset, nullptr,
};

#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// --- Module functions ---

PyObject* py_is_binary_merged_tuning(PyObject*, PyObject* args) {
    Py_buffer view{};
    if (!PyArg_ParseTuple(args, "y*", &view)) {
        PyErr_Clear();
        Py_RETURN_FALSE;
    }
    const bool is_bin = view.len >= 4 && std::memcmp(view.buf, "DATA", 4) == 0;
    PyBuffer_Release(&view);
    if (is_bin) {
        Py_RETURN_TRUE;
    }
    Py_RETURN_FALSE;
}

PyMethodDef g_tuning_methods[] = {
    {"is_binary_merged_tuning", py_is_binary_merged_tuning, METH_VARARGS,
     "Check whether a resource is encoded in binary tuning format (DATA magic)."},
    {nullptr, nullptr, 0, nullptr},
};

PyModuleDef g_tuning_module = {
    PyModuleDef_HEAD_INIT, "_tuning", "Tuning System Interface", -1,
    g_tuning_methods, nullptr, nullptr, nullptr, nullptr,
};

PyMODINIT_FUNC PyInit__tuning(void) {
    if (PyType_Ready(&g_binary_tuning_type) < 0 ||
        PyType_Ready(&g_binary_tuning_element_type) < 0 ||
        PyType_Ready(&g_binary_tuning_iter_type) < 0) {
        return nullptr;
    }
    PyObject* mod = PyModule_Create(&g_tuning_module);
    if (!mod) return nullptr;

    Py_INCREF(&g_binary_tuning_type);
    PyModule_AddObject(mod, "BinaryTuning", reinterpret_cast<PyObject*>(&g_binary_tuning_type));
    Py_INCREF(&g_binary_tuning_element_type);
    PyModule_AddObject(mod, "BinaryTuningElement", reinterpret_cast<PyObject*>(&g_binary_tuning_element_type));
    Py_INCREF(&g_binary_tuning_iter_type);
    PyModule_AddObject(mod, "BinaryTuningElementIterator", reinterpret_cast<PyObject*>(&g_binary_tuning_iter_type));
    return mod;
}

} // namespace

bool register_tuning_shim() {
    return PyImport_AppendInittab("_tuning", &PyInit__tuning) != -1;
}

} // namespace opents4::runtime::py_shims

#endif
