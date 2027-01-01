"""Tests of the logic in machine, check, check_names, build, try, release, desktop_link, linux_package and make_icon:

    uv run --no-project --with pillow python -I tools/test_tools.py
"""
from __future__ import annotations

import contextlib
import importlib
import io
import struct
import sys
import tarfile
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import build
import build_setup
import check
import check_names
import desktop_link
import linux_package
import machine
import release

try_spot = importlib.import_module("try")
try:
    import make_icon
except ImportError:  # no pillow
    make_icon = None


class Check(unittest.TestCase):
    def test_steps(self):
        self.assertEqual(check.options([]).steps, ["format", "tidy", "xp", "asan", "affected", "linux"])
        # the CI builds the release anyway (build.yml)
        self.assertEqual(check.options(["--full"]).steps, ["format", "tidy", "asan", "affected", "leak", "linux"])
        self.assertEqual(check.options(["--only", "format,tidy"]).steps, ["format", "tidy"])

    def test_anvil_only_on_a_tag(self):
        with tempfile.TemporaryDirectory() as folder, contextlib.redirect_stdout(io.StringIO()):
            def problem(cmake: str) -> str:
                (Path(folder) / "CMakeLists.txt").write_text(cmake, encoding="utf-8")
                return check.anvil_problem(Path(folder))

            # "x" is no repository, so the tag is not looked up.
            declare = "FetchContent_Declare(anvil GIT_REPOSITORY x GIT_TAG {})"
            self.assertEqual(problem(declare.format("v0.11.0")), "")
            self.assertIn("master", problem(declare.format("master")))
            self.assertIn("no FetchContent_Declare", problem("project(x)"))

    def test_settings_are_lines_that_check_sh_and_sauber_can_read(self):
        text = (TOOLS / "check.py").read_text(encoding="utf-8")
        for name in ("ARCH", "FOLDERS", "EXTENSIONS", "TEST_EXE", "BACKGROUND_ENV", "TIDY_SKIP"):
            self.assertRegex(text, rf'(?m)^{name} = "', name)


class Portable(unittest.TestCase):
    def test_portable_holds_the_names_of_the_setup(self):
        with tempfile.TemporaryDirectory() as folder:
            for source, _ in build_setup.PORTABLE:
                (Path(folder) / source).parent.mkdir(parents=True, exist_ok=True)
                (Path(folder) / source).write_bytes(b"x")
            archive = build_setup.portable("1.2.3", Path(folder))
            self.assertEqual(archive.name, "re-gruntz-1.2.3-portable.zip")
            names = ("re-gruntz.exe", "re-gruntz-launcher.exe", "LICENSE.txt", "NOTICE.txt", "THIRD_PARTY.txt",
                     "OFL-Archivo.txt", "README.txt")
            with zipfile.ZipFile(archive) as packed:
                self.assertEqual(packed.namelist(), [f"re-gruntz/{name}" for name in names])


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

    def test_the_release_needs_what_build_yml_uploads(self):
        workflow = (TOOLS.parent / ".github/workflows/build.yml").read_text(encoding="utf-8")
        self.assertRegex((TOOLS.parent / "CMakeLists.txt").read_text(encoding="utf-8"), r"project\(gruntz VERSION \d")
        for name in release.RELEASE_FILES:
            suffix = name.removeprefix("re-gruntz-")
            self.assertIn(f"name: ${{{{ env.PROJECT }}}}-{suffix}\n", workflow)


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


class LinuxPackage(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)

    def file(self, path: str, text: str = "x") -> None:
        target = self.root / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(text, encoding="utf-8")

    def test_reads_libraries_and_newest_glibc(self):
        dump = """  NEEDED               libm.so.6
  NEEDED               libc.so.6
  required from libc.so.6:
    0x06969187 0x00 04 GLIBC_2.27
    0x09691972 0x00 05 GLIBC_2.2.5
    0x0963cf85 0x00 06 GLIBC_PRIVATE
"""
        self.assertEqual(linux_package.needs(dump), (["libm.so.6", "libc.so.6"], (2, 27)))

    def test_the_archive_holds_exactly_these_files(self):
        built = ["gruntz", "re-gruntz-launcher", "TimGM6mb.sf2", "OFL-Archivo.txt", "SDL2-LICENSE.txt"]
        for name in [*built, "gruntz.needs"]:
            self.file(f"stage/{name}")
        kept = ["LICENSE", "NOTICE", "THIRD_PARTY.md", "tools/linux/README.txt", "tools/linux/TimGM6mb-LICENSE.txt"]
        for path in [*kept, "routes/01_a.route", "routes/.DS_Store"]:
            self.file(f"repo/{path}")
        archive = self.root / "out.tar.gz"
        linux_package.pack(self.root / "stage", self.root / "repo", archive)
        with tarfile.open(archive) as tar:
            modes = {entry.name: entry.mode for entry in tar.getmembers()}
        expected = [*built, "LICENSE", "NOTICE", "THIRD_PARTY.md", "README.txt", "TimGM6mb-LICENSE.txt",
                    "routes", "routes/01_a.route"]
        self.assertEqual(sorted(modes), sorted(["re-gruntz", *(f"re-gruntz/{name}" for name in expected)]))
        self.assertEqual(modes["re-gruntz/gruntz"], 0o755)
        self.assertEqual(modes["re-gruntz/TimGM6mb.sf2"], 0o644)

    def test_without_a_version_the_cached_one_is_dropped(self):
        self.assertIn(" -UGRUNTZ_VERSION ", linux_package.build_steps(None))
        self.assertIn(' -DGRUNTZ_VERSION="$VERSION" ', linux_package.build_steps("1.2.0"))

    def problems(self, log: str, game_exit: str, picture: bool, with_data: bool) -> list[str]:
        self.file("re-gruntz/gruntz.log", log)
        self.file("launcher.exit", "0\n")
        self.file("launcher.png")
        self.file("game.exit", game_exit)
        if picture:
            self.file("menu.bmp")
        return linux_package.try_problems(self.root, with_data)

    def test_without_data_the_game_stops_and_says_why(self):
        missing = "game folder: /game\nAbbruch: Datei nicht lesbar: /game/GRUNTZ.REZ"
        self.assertEqual(self.problems(missing, "1\n", False, False), [])
        self.assertEqual(self.problems(missing, "139\n", False, False), ["the game did not stop with the reason"])
        self.assertEqual(len(self.problems("", "139\n", False, False)), 2)

    def test_with_data_the_game_draws_its_menu(self):
        started = "game folder: /game"
        self.assertEqual(self.problems(started, "0\n", False, True), ["the game drew no picture"])
        self.assertEqual(self.problems(started, "0\n", True, True), [])


if __name__ == "__main__":
    unittest.main()
