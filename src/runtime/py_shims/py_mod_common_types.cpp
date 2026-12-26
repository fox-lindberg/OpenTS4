// src/runtime/py_shims/py_mod_common_types.cpp
//
// Clean-room _common_types shim exposing numeric pack enum IDs required for
// sims4.common.Pack reflection, tuning pack-filtering, and CC mod compatibility.
// Contains only public integer pack codes (no titles, metadata, or assets).

#include "runtime/py_shims/py_shims.hpp"

#ifdef OPENTS4_ENABLE_PYTHON37

#define PY_SSIZE_T_CLEAN
#include <Python.h>

namespace opents4::runtime::py_shims {

namespace {

PyModuleDef g_common_types_module = {
    PyModuleDef_HEAD_INIT, "_common_types", "OpenTS4 _common_types shim", -1,
    nullptr, nullptr, nullptr, nullptr, nullptr,
};

PyMODINIT_FUNC PyInit__common_types(void) {
    PyObject* mod = PyModule_Create(&g_common_types_module);
    if (!mod) return nullptr;
    PyModule_AddIntConstant(mod, "BASE_GAME", 0);
    PyModule_AddIntConstant(mod, "SP01", 1);
    PyModule_AddIntConstant(mod, "GP01", 2);
    PyModule_AddIntConstant(mod, "EP01", 3);
    PyModule_AddIntConstant(mod, "SP02", 4);
    PyModule_AddIntConstant(mod, "FP01", 5);
    PyModule_AddIntConstant(mod, "GP02", 6);
    PyModule_AddIntConstant(mod, "SP03", 7);
    PyModule_AddIntConstant(mod, "SP04", 8);
    PyModule_AddIntConstant(mod, "EP02", 9);
    PyModule_AddIntConstant(mod, "GP03", 10);
    PyModule_AddIntConstant(mod, "SP05", 11);
    PyModule_AddIntConstant(mod, "SP06", 12);
    PyModule_AddIntConstant(mod, "SP07", 13);
    PyModule_AddIntConstant(mod, "SP08", 14);
    PyModule_AddIntConstant(mod, "SP09", 15);
    PyModule_AddIntConstant(mod, "SP10", 16);
    PyModule_AddIntConstant(mod, "GP04", 17);
    PyModule_AddIntConstant(mod, "GP05", 18);
    PyModule_AddIntConstant(mod, "GP06", 19);
    PyModule_AddIntConstant(mod, "GP07", 20);
    PyModule_AddIntConstant(mod, "GP08", 21);
    PyModule_AddIntConstant(mod, "GP09", 22);
    PyModule_AddIntConstant(mod, "GP10", 23);
    PyModule_AddIntConstant(mod, "EP03", 24);
    PyModule_AddIntConstant(mod, "EP04", 25);
    PyModule_AddIntConstant(mod, "EP05", 26);
    PyModule_AddIntConstant(mod, "EP06", 27);
    PyModule_AddIntConstant(mod, "EP07", 28);
    PyModule_AddIntConstant(mod, "EP08", 29);
    PyModule_AddIntConstant(mod, "EP09", 30);
    PyModule_AddIntConstant(mod, "EP10", 31);
    PyModule_AddIntConstant(mod, "SP11", 32);
    PyModule_AddIntConstant(mod, "SP12", 33);
    PyModule_AddIntConstant(mod, "SP13", 34);
    PyModule_AddIntConstant(mod, "SP14", 35);
    PyModule_AddIntConstant(mod, "SP15", 36);
    PyModule_AddIntConstant(mod, "SP16", 37);
    PyModule_AddIntConstant(mod, "SP17", 38);
    PyModule_AddIntConstant(mod, "SP18", 39);
    PyModule_AddIntConstant(mod, "SP19", 40);
    PyModule_AddIntConstant(mod, "SP20", 41);
    PyModule_AddIntConstant(mod, "SP21", 42);
    PyModule_AddIntConstant(mod, "SP22", 43);
    PyModule_AddIntConstant(mod, "SP23", 44);
    PyModule_AddIntConstant(mod, "SP24", 45);
    PyModule_AddIntConstant(mod, "SP25", 46);
    PyModule_AddIntConstant(mod, "SP26", 47);
    PyModule_AddIntConstant(mod, "SP27", 48);
    PyModule_AddIntConstant(mod, "SP28", 49);
    PyModule_AddIntConstant(mod, "SP29", 50);
    PyModule_AddIntConstant(mod, "SP30", 51);
    PyModule_AddIntConstant(mod, "EP11", 52);
    PyModule_AddIntConstant(mod, "EP12", 53);
    PyModule_AddIntConstant(mod, "EP13", 54);
    PyModule_AddIntConstant(mod, "EP14", 55);
    PyModule_AddIntConstant(mod, "EP15", 56);
    PyModule_AddIntConstant(mod, "EP16", 57);
    PyModule_AddIntConstant(mod, "EP17", 58);
    PyModule_AddIntConstant(mod, "EP18", 59);
    PyModule_AddIntConstant(mod, "EP19", 60);
    PyModule_AddIntConstant(mod, "EP20", 61);
    PyModule_AddIntConstant(mod, "GP11", 62);
    PyModule_AddIntConstant(mod, "GP12", 63);
    PyModule_AddIntConstant(mod, "GP13", 64);
    PyModule_AddIntConstant(mod, "GP14", 65);
    PyModule_AddIntConstant(mod, "GP15", 66);
    PyModule_AddIntConstant(mod, "GP16", 67);
    PyModule_AddIntConstant(mod, "GP17", 68);
    PyModule_AddIntConstant(mod, "GP18", 69);
    PyModule_AddIntConstant(mod, "GP19", 70);
    PyModule_AddIntConstant(mod, "GP20", 71);
    PyModule_AddIntConstant(mod, "SP31", 72);
    PyModule_AddIntConstant(mod, "SP32", 73);
    PyModule_AddIntConstant(mod, "SP33", 74);
    PyModule_AddIntConstant(mod, "SP34", 75);
    PyModule_AddIntConstant(mod, "SP35", 76);
    PyModule_AddIntConstant(mod, "SP36", 77);
    PyModule_AddIntConstant(mod, "SP37", 78);
    PyModule_AddIntConstant(mod, "SP38", 79);
    PyModule_AddIntConstant(mod, "SP39", 80);
    PyModule_AddIntConstant(mod, "SP40", 81);
    PyModule_AddIntConstant(mod, "SP41", 82);
    PyModule_AddIntConstant(mod, "SP42", 83);
    PyModule_AddIntConstant(mod, "SP43", 84);
    PyModule_AddIntConstant(mod, "SP44", 85);
    PyModule_AddIntConstant(mod, "SP45", 86);
    PyModule_AddIntConstant(mod, "SP46", 87);
    PyModule_AddIntConstant(mod, "SP47", 88);
    PyModule_AddIntConstant(mod, "SP48", 89);
    PyModule_AddIntConstant(mod, "SP49", 90);
    PyModule_AddIntConstant(mod, "SP50", 91);
    PyModule_AddIntConstant(mod, "SP51", 92);
    PyModule_AddIntConstant(mod, "SP52", 93);
    PyModule_AddIntConstant(mod, "SP53", 94);
    PyModule_AddIntConstant(mod, "SP54", 95);
    PyModule_AddIntConstant(mod, "SP55", 96);
    PyModule_AddIntConstant(mod, "SP56", 97);
    PyModule_AddIntConstant(mod, "SP57", 98);
    PyModule_AddIntConstant(mod, "SP58", 99);
    PyModule_AddIntConstant(mod, "SP59", 100);
    PyModule_AddIntConstant(mod, "SP60", 101);
    PyModule_AddIntConstant(mod, "SP61", 102);
    PyModule_AddIntConstant(mod, "SP62", 103);
    PyModule_AddIntConstant(mod, "SP63", 104);
    PyModule_AddIntConstant(mod, "SP64", 105);
    PyModule_AddIntConstant(mod, "SP65", 106);
    PyModule_AddIntConstant(mod, "SP66", 107);
    PyModule_AddIntConstant(mod, "SP67", 108);
    PyModule_AddIntConstant(mod, "SP68", 109);
    PyModule_AddIntConstant(mod, "SP69", 110);
    PyModule_AddIntConstant(mod, "SP70", 111);
    PyModule_AddIntConstant(mod, "SP71", 112);
    PyModule_AddIntConstant(mod, "SP72", 113);
    PyModule_AddIntConstant(mod, "SP73", 114);
    PyModule_AddIntConstant(mod, "SP74", 115);
    PyModule_AddIntConstant(mod, "SP75", 116);
    PyModule_AddIntConstant(mod, "SP76", 117);
    PyModule_AddIntConstant(mod, "SP77", 118);
    PyModule_AddIntConstant(mod, "SP78", 119);
    PyModule_AddIntConstant(mod, "SP79", 120);
    PyModule_AddIntConstant(mod, "SP80", 121);
    PyModule_AddIntConstant(mod, "SP81", 122);
    PyModule_AddIntConstant(mod, "SP82", 123);
    PyModule_AddIntConstant(mod, "SP83", 124);
    PyModule_AddIntConstant(mod, "SP84", 125);
    PyModule_AddIntConstant(mod, "SP85", 126);
    PyModule_AddIntConstant(mod, "SP86", 127);
    PyModule_AddIntConstant(mod, "SP87", 128);
    PyModule_AddIntConstant(mod, "SP88", 129);
    PyModule_AddIntConstant(mod, "SP89", 130);
    PyModule_AddIntConstant(mod, "SP90", 131);
    PyModule_AddIntConstant(mod, "SP91", 132);
    PyModule_AddIntConstant(mod, "SP92", 133);
    PyModule_AddIntConstant(mod, "SP93", 134);
    PyModule_AddIntConstant(mod, "SP94", 135);
    PyModule_AddIntConstant(mod, "SP95", 136);
    PyModule_AddIntConstant(mod, "SP96", 137);
    PyModule_AddIntConstant(mod, "SP97", 138);
    PyModule_AddIntConstant(mod, "SP98", 139);
    PyModule_AddIntConstant(mod, "SP99", 140);
    PyModule_AddIntConstant(mod, "EP21", 141);
    PyModule_AddIntConstant(mod, "EP22", 142);
    PyModule_AddIntConstant(mod, "EP23", 143);
    PyModule_AddIntConstant(mod, "EP24", 144);
    PyModule_AddIntConstant(mod, "EP25", 145);
    PyModule_AddIntConstant(mod, "EP26", 146);
    PyModule_AddIntConstant(mod, "EP27", 147);
    PyModule_AddIntConstant(mod, "EP28", 148);
    PyModule_AddIntConstant(mod, "EP29", 149);
    PyModule_AddIntConstant(mod, "INVALID", 255);
    PyModule_AddIntConstant(mod, "EP30", 256);
    PyModule_AddIntConstant(mod, "EP31", 257);
    PyModule_AddIntConstant(mod, "EP32", 258);
    PyModule_AddIntConstant(mod, "EP33", 259);
    PyModule_AddIntConstant(mod, "EP34", 260);
    PyModule_AddIntConstant(mod, "EP35", 261);
    PyModule_AddIntConstant(mod, "EP36", 262);
    PyModule_AddIntConstant(mod, "EP37", 263);
    PyModule_AddIntConstant(mod, "EP38", 264);
    PyModule_AddIntConstant(mod, "EP39", 265);
    PyModule_AddIntConstant(mod, "EP40", 266);
    PyModule_AddIntConstant(mod, "EP41", 267);
    PyModule_AddIntConstant(mod, "EP42", 268);
    PyModule_AddIntConstant(mod, "EP43", 269);
    PyModule_AddIntConstant(mod, "EP44", 270);
    PyModule_AddIntConstant(mod, "EP45", 271);
    PyModule_AddIntConstant(mod, "EP46", 272);
    PyModule_AddIntConstant(mod, "EP47", 273);
    PyModule_AddIntConstant(mod, "EP48", 274);
    PyModule_AddIntConstant(mod, "EP49", 275);
    PyModule_AddIntConstant(mod, "GP21", 756);
    PyModule_AddIntConstant(mod, "GP22", 757);
    PyModule_AddIntConstant(mod, "GP23", 758);
    PyModule_AddIntConstant(mod, "GP24", 759);
    PyModule_AddIntConstant(mod, "GP25", 760);
    PyModule_AddIntConstant(mod, "GP26", 761);
    PyModule_AddIntConstant(mod, "GP27", 762);
    PyModule_AddIntConstant(mod, "GP28", 763);
    PyModule_AddIntConstant(mod, "GP29", 764);
    PyModule_AddIntConstant(mod, "GP30", 765);
    PyModule_AddIntConstant(mod, "GP31", 766);
    PyModule_AddIntConstant(mod, "GP32", 767);
    PyModule_AddIntConstant(mod, "GP33", 768);
    PyModule_AddIntConstant(mod, "GP34", 769);
    PyModule_AddIntConstant(mod, "GP35", 770);
    PyModule_AddIntConstant(mod, "GP36", 771);
    PyModule_AddIntConstant(mod, "GP37", 772);
    PyModule_AddIntConstant(mod, "GP38", 773);
    PyModule_AddIntConstant(mod, "GP39", 774);
    PyModule_AddIntConstant(mod, "GP40", 775);
    PyModule_AddIntConstant(mod, "1000", 1000);
    PyModule_AddIntConstant(mod, "1001", 1001);
    PyModule_AddIntConstant(mod, "1002", 1002);
    PyModule_AddIntConstant(mod, "1003", 1003);
    PyModule_AddIntConstant(mod, "1004", 1004);
    PyModule_AddIntConstant(mod, "1005", 1005);
    PyModule_AddIntConstant(mod, "1006", 1006);
    PyModule_AddIntConstant(mod, "1007", 1007);
    PyModule_AddIntConstant(mod, "1008", 1008);
    PyModule_AddIntConstant(mod, "1009", 1009);
    PyModule_AddIntConstant(mod, "1010", 1010);
    PyModule_AddIntConstant(mod, "1011", 1011);
    PyModule_AddIntConstant(mod, "1012", 1012);
    PyModule_AddIntConstant(mod, "1013", 1013);
    PyModule_AddIntConstant(mod, "1014", 1014);
    PyModule_AddIntConstant(mod, "1015", 1015);
    PyModule_AddIntConstant(mod, "1016", 1016);
    PyModule_AddIntConstant(mod, "1017", 1017);
    PyModule_AddIntConstant(mod, "1018", 1018);
    PyModule_AddIntConstant(mod, "1019", 1019);
    PyModule_AddIntConstant(mod, "1020", 1020);
    PyModule_AddIntConstant(mod, "1021", 1021);
    PyModule_AddIntConstant(mod, "1022", 1022);
    PyModule_AddIntConstant(mod, "1023", 1023);
    PyModule_AddIntConstant(mod, "1024", 1024);
    return mod;
}

} // namespace

bool register_common_types_shim() {
    return PyImport_AppendInittab("_common_types", &PyInit__common_types) != -1;
}

} // namespace opents4::runtime::py_shims

#endif
