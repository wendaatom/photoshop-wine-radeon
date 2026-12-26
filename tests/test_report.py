# SPDX-License-Identifier: LGPL-2.1-or-later
import runpy
from pathlib import Path
import unittest

parse = runpy.run_path(str(Path(__file__).resolve().parents[1] / "tools/radeon-run.py"))["parse_native_report"]


class ReportTest(unittest.TestCase):
    def test_native_radeon(self):
        text = """Start platform native
  # devices: 1
  Device 0
    Name: AMD Radeon RX 6950 XT (RADV NAVI21)
    VRAM: 16,368 MB
    Device version: 12.0 (12.0)
End platform native
Start platform OpenCL
  Device 0
    Name: Not a Direct3D adapter
    VRAM: 8192 MB
    Device version: 3.1
"""
        self.assertEqual(parse(text), [("AMD Radeon RX 6950 XT (RADV NAVI21)", 16368, "12.0 (12.0)")])

    def test_opencl_only_not_counted(self):
        self.assertEqual(parse("Start platform native\n  # devices: 0\nEnd platform native\n"
                               "Start platform OpenCL\nDevice 0\nName: OpenCL only\n"), [])

    def test_incomplete_adapter_is_not_success(self):
        self.assertEqual(parse("Start platform native\nDevice 0\nName: no RAM\nEnd platform native"), [])


if __name__ == "__main__":
    unittest.main()
