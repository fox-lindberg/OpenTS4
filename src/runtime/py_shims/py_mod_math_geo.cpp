// src/runtime/py_shims/py_mod_math_geo.cpp
//
// Clean-room _math and _geometry C-extension shims exposing Vector2/3,
// Quaternion, Transform, Location, curves, Polygon, Circle, Rect, QuadTree,
// and standard geometric constants expected by uid, core, and simulation zips.

#include "runtime/py_shims/py_shims.hpp"

#ifdef OPENTS4_ENABLE_PYTHON37

#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include <cmath>

namespace opents4::runtime::py_shims {

namespace {

constexpr double kTwoPi = 6.28318530717958647692;

PyObject* py_mod_2pi(PyObject*, PyObject* args) {
    double angle = 0.0;
    if (!PyArg_ParseTuple(args, "d", &angle)) return nullptr;
    double r = std::fmod(angle, kTwoPi);
    if (r < 0.0) r += kTwoPi;
    return PyFloat_FromDouble(r);
}

PyObject* py_geo_noop_none(PyObject*, PyObject*) { Py_RETURN_NONE; }
PyObject* py_geo_empty_list(PyObject*, PyObject*) { return PyList_New(0); }
PyObject* py_geo_zero_float(PyObject*, PyObject*) { return PyFloat_FromDouble(0.0); }

PyMethodDef g_math_methods[] = {
    {"minimum_distance", py_geo_zero_float, METH_VARARGS, "Minimum distance stub"},
    {"mod_2pi", py_mod_2pi, METH_VARARGS, "Wrap angle into [0, 2*pi)"},
    {nullptr, nullptr, 0, nullptr},
};

PyModuleDef g_math_module = {
    PyModuleDef_HEAD_INIT, "_math", "OpenTS4 _math shim", -1,
    g_math_methods, nullptr, nullptr, nullptr, nullptr,
};

PyMODINIT_FUNC PyInit__math(void) {
    PyObject* mod = PyModule_Create(&g_math_module);
    if (!mod) return nullptr;

    PyRun_SimpleString(
        "class _O4Vec2:\n"
        "    __slots__ = ('x', 'y')\n"
        "    def __init__(self, x=0.0, y=0.0, *a, **k): self.x = float(x); self.y = float(y)\n"
        "    def __repr__(self): return 'Vector2(%r, %r)' % (self.x, self.y)\n"
        "    def __add__(self, o): return _O4Vec2(self.x + o.x, self.y + o.y)\n"
        "    def __sub__(self, o): return _O4Vec2(self.x - o.x, self.y - o.y)\n"
        "    def __mul__(self, s): return _O4Vec2(self.x * s, self.y * s)\n"
        "    __rmul__ = __mul__\n"
        "    def __truediv__(self, s): return _O4Vec2(self.x / s, self.y / s)\n"
        "    def __neg__(self): return _O4Vec2(-self.x, -self.y)\n"
        "    def magnitude_squared(self): return self.x * self.x + self.y * self.y\n"
        "    def magnitude(self): return (self.x * self.x + self.y * self.y) ** 0.5\n"
        "    @staticmethod\n"
        "    def ZERO(): return _O4Vec2(0.0, 0.0)\n"
        "    @staticmethod\n"
        "    def ONE(): return _O4Vec2(1.0, 1.0)\n"
        "    @staticmethod\n"
        "    def X_AXIS(): return _O4Vec2(1.0, 0.0)\n"
        "    @staticmethod\n"
        "    def Y_AXIS(): return _O4Vec2(0.0, 1.0)\n"
        "class _O4Vec3:\n"
        "    __slots__ = ('x', 'y', 'z')\n"
        "    def __init__(self, x=0.0, y=0.0, z=0.0, *a, **k): self.x = float(x); self.y = float(y); self.z = float(z)\n"
        "    def __repr__(self): return 'Vector3(%r, %r, %r)' % (self.x, self.y, self.z)\n"
        "    def __iter__(self): yield self.x; yield self.y; yield self.z\n"
        "    def __add__(self, o): return _O4Vec3(self.x + o.x, self.y + o.y, self.z + o.z)\n"
        "    def __sub__(self, o): return _O4Vec3(self.x - o.x, self.y - o.y, self.z - o.z)\n"
        "    def __mul__(self, s): return _O4Vec3(self.x * s, self.y * s, self.z * s)\n"
        "    __rmul__ = __mul__\n"
        "    def __truediv__(self, s): return _O4Vec3(self.x / s, self.y / s, self.z / s)\n"
        "    def __neg__(self): return _O4Vec3(-self.x, -self.y, -self.z)\n"
        "    def magnitude_squared(self): return self.x * self.x + self.y * self.y + self.z * self.z\n"
        "    def magnitude(self): return (self.x * self.x + self.y * self.y + self.z * self.z) ** 0.5\n"
        "    def magnitude_2d_squared(self): return self.x * self.x + self.z * self.z\n"
        "    def magnitude_2d(self): return (self.x * self.x + self.z * self.z) ** 0.5\n"
        "    @staticmethod\n"
        "    def ZERO(): return _O4Vec3(0.0, 0.0, 0.0)\n"
        "    @staticmethod\n"
        "    def ONE(): return _O4Vec3(1.0, 1.0, 1.0)\n"
        "    @staticmethod\n"
        "    def X_AXIS(): return _O4Vec3(1.0, 0.0, 0.0)\n"
        "    @staticmethod\n"
        "    def Y_AXIS(): return _O4Vec3(0.0, 1.0, 0.0)\n"
        "    @staticmethod\n"
        "    def Z_AXIS(): return _O4Vec3(0.0, 0.0, 1.0)\n"
        "class _O4Quat:\n"
        "    __slots__ = ('x', 'y', 'z', 'w')\n"
        "    def __init__(self, x=0.0, y=0.0, z=0.0, w=1.0, *a, **k):\n"
        "        self.x = float(x); self.y = float(y); self.z = float(z); self.w = float(w)\n"
        "    @staticmethod\n"
        "    def IDENTITY(): return _O4Quat(0.0, 0.0, 0.0, 1.0)\n"
        "class _O4Transform:\n"
        "    def __init__(self, translation=None, orientation=None, *a, **k):\n"
        "        self.translation = translation if translation is not None else _O4Vec3()\n"
        "        self.orientation = orientation if orientation is not None else _O4Quat()\n"
        "    @staticmethod\n"
        "    def IDENTITY(): return _O4Transform()\n"
        "class _O4Location:\n"
        "    def __init__(self, transform=None, routing_surface=None, *a, **k):\n"
        "        self.transform = transform if transform is not None else _O4Transform()\n"
        "        self.routing_surface = routing_surface\n"
        "class _O4Curve:\n"
        "    def __init__(self, points=None, *a, **k): self.points = list(points) if points else []\n"
        "    def get(self, x): return 0.0\n"
    );
    PyObject* m = PyImport_AddModule("__main__");
    if (m) {
        auto add_cls = [&](const char* py_name, const char* attr_name) {
            PyObject* obj = PyObject_GetAttrString(m, py_name);
            if (obj) PyModule_AddObject(mod, attr_name, obj);
        };
        add_cls("_O4Vec2", "Vector2");
        add_cls("_O4Vec3", "Vector3");
        add_cls("_O4Vec3", "Vector3Immutable");
        add_cls("_O4Quat", "Quaternion");
        add_cls("_O4Quat", "QuaternionImmutable");
        add_cls("_O4Transform", "Transform");
        add_cls("_O4Location", "Location");
        add_cls("_O4Curve", "LinearCurve");
        add_cls("_O4Curve", "CircularUtilityCurve");
        add_cls("_O4Curve", "WeightedUtilityCurve");
    }
    return mod;
}

PyMethodDef g_geo_methods[] = {
    {"angular_weighted_average", py_geo_zero_float, METH_VARARGS, "Stub"},
    {"find_intersection_points", py_geo_empty_list, METH_VARARGS, "Stub"},
    {"generate_circle_constraint", py_geo_noop_none, METH_VARARGS, "Stub"},
    {"generate_cone_constraint", py_geo_noop_none, METH_VARARGS, "Stub"},
    {"interval_from_facing_angle", py_geo_noop_none, METH_VARARGS, "Stub"},
    {nullptr, nullptr, 0, nullptr},
};

PyModuleDef g_geo_module = {
    PyModuleDef_HEAD_INIT, "_geometry", "OpenTS4 _geometry shim", -1,
    g_geo_methods, nullptr, nullptr, nullptr, nullptr,
};

PyMODINIT_FUNC PyInit__geometry(void) {
    PyObject* mod = PyModule_Create(&g_geo_module);
    if (!mod) return nullptr;

    PyModule_AddIntConstant(mod, "OBJECT_QUAD_TREE_QUERY_FLAG_IGNORE_BOUNDS", 1);
    PyModule_AddIntConstant(mod, "OBJECT_QUAD_TREE_QUERY_FLAG_IGNORE_SURFACE", 2);
    PyModule_AddIntConstant(mod, "OBJECT_QUAD_TREE_QUERY_FLAG_IGNORE_SURFACE_TYPE", 4);
    PyModule_AddIntConstant(mod, "OBJECT_QUAD_TREE_QUERY_FLAG_ONLY_FULLY_CONTAINED", 8);
    PyModule_AddIntConstant(mod, "OBJECT_QUAD_TREE_QUERY_FLAG_MUST_NOT_CONTAIN_QUERY_BOUNDS", 16);
    PyModule_AddIntConstant(mod, "OBJECT_QUAD_TREE_QUERY_FLAG_STOP_AT_FIRST_RESULT", 32);

    PyRun_SimpleString(
        "class _O4GeoStub:\n"
        "    def __init__(self, *a, **k): pass\n"
    );
    PyObject* m = PyImport_AddModule("__main__");
    if (m) {
        const char* names[] = {
            "AbsoluteOrientationRange", "AngularInterval", "Circle",
            "CompoundPolygon", "Polygon", "QuadTree", "Rect",
            "RelativeFacingRange", "RelativeFacingWithCircle",
        };
        for (const char* n : names) {
            PyObject* obj = PyObject_GetAttrString(m, "_O4GeoStub");
            if (obj) PyModule_AddObject(mod, n, obj);
        }
    }
    return mod;
}

} // namespace

bool register_math_geo_shims() {
    return PyImport_AppendInittab("_math", &PyInit__math) != -1 &&
           PyImport_AppendInittab("_geometry", &PyInit__geometry) != -1;
}

} // namespace opents4::runtime::py_shims

#endif
