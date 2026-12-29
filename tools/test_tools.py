"""Tests of the logic in machine, check, check_names, build, try, release, desktop_link and make_icon:

    uv run --no-project --with pillow python -I tools/test_tools.py
"""
from __future__ import annotations

import contextlib
import importlib
import io
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import build
import check
import check_names
import desktop_link
import machine
import release

try_spot = importlib.import_module("try")
try:
    import make_icon
except ImportError:  # no pillow
    make_icon = None


class Check(unittest.TestCase):
    def test_steps(self):
        self.assertEqual(check.options([]).steps, ["format", "tidy", "asan", "linux"])
        self.assertEqual(check.options(["--full"]).steps, list(check.STEPS))
        self.assertEqual(check.options(["--only", "format,tidy"]).steps, ["format", "tidy"])

    def test_anvil_only_on_a_tag(self):
        declare = "FetchContent_Declare(anvil GIT_REPOSITORY x GIT_TAG {})"
        self.assertEqual(check.anvil_problem(declare.format("v0.11.0")), "")
        self.assertIn("master", check.anvil_problem(declare.format("master")))
        self.assertIn("missing", check.anvil_problem("project(x)"))

    def test_settings_are_lines_that_check_sh_and_sauber_can_read(self):
        text = (TOOLS / "check.py").read_text(encoding="utf-8")
        for name in ("ARCH", "FOLDERS", "EXTENSIONS", "TEST_EXE", "BACKGROUND_ENV", "TIDY_SKIP"):
            self.assertRegex(text, rf'(?m)^{name} = "', name)


class Names(unittest.TestCase):
    def test_the_same_name_in_two_headers_stops(self):
        with tempfile.TemporaryDirectory() as folder, contextlib.redirect_stdout(io.StringIO()) as out:
            (Path(folder) / "engine").mkdir()
            (Path(folder) / "engine/a.h").write_text("namespace a {\nstruct Vertex {\n};\n}  // namespace a\n", "utf-8")
            check_names.main(Path(folder))
            (Path(folder) / "engine/b.h").write_text("namespace a {\nclass Vertex : Base {\n", "utf-8")
            with self.assertRaises(SystemExit):
                check_names.main(Path(folder))
        self.assertIn("a::Vertex: engine/a.h, engine/b.h", out.getvalue())

    def test_a_nested_type_defined_outside_its_class_is_not_the_class(self):
        text = "class Page {\nstruct Page::Button {\nstruct Page::Row : Base {\nclass Sheet final : Page {\n"
        self.assertEqual(check_names.type_names(text), {"Page", "Sheet"})


@unittest.skipUnless(machine.WINDOWS, "taskkill")
class Build(unittest.TestCase):
    def run_limited(self, code: str, seconds: float) -> str:
        with contextlib.redirect_stdout(io.StringIO()), self.assertRaises(SystemExit) as stopped:
            build.limited("test", seconds, [sys.executable, "-u", "-c", code], lines=True)
        return str(stopped.exception)

    def test_the_time_limit_names_the_hanging_case(self):
        self.assertIn("hangs in: door", self.run_limited("import time; print('== door'); time.sleep(60)", 3))

    def test_the_limit_per_case_and_a_failure(self):
        self.assertIn("per case exceeded in door", self.run_limited("print('== door'); raise SystemExit(124)", 30))
        self.assertIn("exit code 2", self.run_limited("raise SystemExit(2)", 30))


class Spots(unittest.TestCase):
    def test_every_line_of_try_txt_is_a_spot(self):
        known = try_spot.spots()
        self.assertEqual(known["menu"][1], [])
        self.assertEqual(known["level1"][1], ["-level", "1", "-skipintro"])

    def test_release_wants_three_numbers(self):
        with self.assertRaisesRegex(SystemExit, "0.3.0"):
            release.main(["1.0", "--dry-run"])


class Windows(unittest.TestCase):
    def test_elsewhere_the_windows_tools_say_so(self):
        with mock.patch.object(machine, "WINDOWS", False):
            for tool in (build.main, desktop_link.main):
                with self.assertRaisesRegex(SystemExit, "Windows"):
                    tool([])


@unittest.skipUnless(make_icon, "needs pillow")
class Icon(unittest.TestCase):
    def test_ico_has_all_sizes_as_bmp(self):
        from PIL import Image
        data = make_icon.ico([Image.new("RGBA", (size, size), (1, 2, 3, 255)) for size in make_icon.SIZES])
        self.assertEqual(struct.unpack_from("<HHH", data), (0, 1, 5))
        for i, size in enumerate(make_icon.SIZES):
            width, *_, offset = struct.unpack_from("<BBBBHHII", data, 6 + 16 * i)
            self.assertEqual(width, size % 256)
            self.assertEqual(struct.unpack_from("<Iii", data, offset), (40, size, 2 * size))


if __name__ == "__main__":
    unittest.main()
