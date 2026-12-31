"""Verify the packaged dependency boundary using synthetic PE/AOT fixtures."""
import contextlib
import importlib.util
import io
import json
from pathlib import Path
import struct
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("portable", ROOT / "scripts/flutter_windows_portable.py")
portable = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(portable)


class FlutterPortableTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.stage = self.root / "stage"
        self.version = "0.1.0-alpha.1"
        self.native = {
            "application": {"version": self.version, "dirty": False},
            "dependencies": [{"name": "libarchive", "path": "third_party/libarchive", "revision": "a" * 40}],
            "external_libraries": [],
        }
        pe = bytearray(70)
        pe[:2] = b"MZ"
        struct.pack_into("<I", pe, 60, 64)
        pe[64:] = b"PE\0\0\x64\x86"
        for name in portable.REQUIRED:
            self.write(name, bytes(pe) if name.endswith((".dll", ".exe")) else b"fixture")
        self.write("data/app.so", b"\x7fELF\x02\x01" + bytes(12) + b"\x3e\x00")
        self.write("litearc-build/licenses/libarchive/LICENSE", b"test-only notice")
        self.write_json("litearc-build/flutter-sdk.json", {
            "nativeConfiguration": "Release", "architecture": "x64",
        })

    def write(self, name, data):
        path = self.stage / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def write_json(self, name, data):
        self.write(name, json.dumps(data).encode("utf-8"))

    def package(self):
        self.write_json("litearc-build/dependency-provenance.json", self.native)
        self.write_json("litearc-build/resolved-dependencies.json", {
            "dependencies": self.native["dependencies"],
        })
        with contextlib.redirect_stdout(io.StringIO()):
            portable.package(self.stage, self.root / "output", self.version)
        return self.root / "output" / portable.artifact_name(self.version)

    def test_current_provenance_requires_no_legacy_qt_field(self):
        archive = self.package()
        self.assertGreater(portable.verify(archive, self.version)["verified_files"], 0)

    def test_retired_source_or_external_runtime_is_rejected(self):
        for field in ("dependencies", "external_libraries"):
            with self.subTest(field=field):
                self.native[field].append({"name": "Qt", "path": "third_party/qt", "revision": "b" * 40})
                with self.assertRaisesRegex(ValueError, "provenance is inconsistent"):
                    self.package()
                self.native[field].pop()

    def test_qt_dll_is_rejected_even_without_provenance_entry(self):
        self.write("Qt6Core.dll", (self.stage / "flutter_windows.dll").read_bytes())
        with self.assertRaisesRegex(ValueError, "Unexpected development, Qt"):
            self.package()


if __name__ == "__main__":
    unittest.main()
