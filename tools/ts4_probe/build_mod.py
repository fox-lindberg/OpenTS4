"""
build_mod.py

Compiles the opents4_probe package with Python 3.7 into legacy .pyc files and
packages them into dist/opents4_probe.ts4script. The Sims 4's importer only
loads .pyc/.pyo members inside .ts4script archives (matching .+\\.py[co]$).
"""

import os
import py_compile
import sys
import tempfile
import zipfile


HERE = os.path.dirname(os.path.abspath(__file__))
SRC_DIR = os.path.join(HERE, "opents4_probe")
DIST_DIR = os.path.join(HERE, "dist")
OUTPUT_SCRIPT = os.path.join(DIST_DIR, "opents4_probe.ts4script")

# Expected Python 3.7 bytecode magic header (3394 -> 0x42 0x0d 0x0d 0x0a).
EXPECTED_PY37_MAGIC = b"\x42\x0d\x0d\x0a"


def collect_py_files(root_dir):
    """Return sorted full paths of all .py files under root_dir."""
    files = []
    for base, _, names in os.walk(root_dir):
        for name in names:
            if name.endswith(".py"):
                files.append(os.path.join(base, name))
    return sorted(files)


def build_compiled_archive(py_files):
    """Compile each .py with the active Python 3.7 interpreter and pack .pyc files."""
    if sys.version_info[:2] != (3, 7):
        raise RuntimeError(
            "build_mod.py must be run with Python 3.7 (got %d.%d.%d)"
            % sys.version_info[:3]
        )

    os.makedirs(DIST_DIR, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp_dir:
        with zipfile.ZipFile(OUTPUT_SCRIPT, "w", compression=zipfile.ZIP_DEFLATED) as zf:
            for src_path in py_files:
                rel_py = os.path.relpath(src_path, HERE)
                rel_pyc = rel_py[:-3] + ".pyc"
                tmp_pyc = os.path.join(tmp_dir, rel_pyc.replace(os.sep, "__"))
                # Use dfile=rel_py so tracebacks inside Sims 4 show clean module paths.
                py_compile.compile(src_path, cfile=tmp_pyc, dfile=rel_py, doraise=True)
                with open(tmp_pyc, "rb") as handle:
                    magic = handle.read(4)
                if magic != EXPECTED_PY37_MAGIC:
                    raise RuntimeError(
                        "Unexpected .pyc magic %r for %s (expected %r)"
                        % (magic, rel_py, EXPECTED_PY37_MAGIC)
                    )
                zf.write(tmp_pyc, arcname=rel_pyc)
    return OUTPUT_SCRIPT


def main():
    py_files = collect_py_files(SRC_DIR)
    if not py_files:
        raise RuntimeError("No Python files found in %s" % (SRC_DIR,))
    out = build_compiled_archive(py_files)
    print(
        "Built %s (%d compiled .pyc files, %d bytes) with Python %d.%d.%d"
        % (out, len(py_files), os.path.getsize(out), *sys.version_info[:3])
    )


if __name__ == "__main__":
    main()
