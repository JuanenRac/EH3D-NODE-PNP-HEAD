# =============================================================================
# EH3D-NODE-PNP-HEAD - tools/test_repository.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""The base of the repository: the version is the same everywhere it is written, and the eight README files exist."""
from __future__ import annotations

import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
README_FILES = ("README.md", "README_spa.md", "README_fra.md", "README_ita.md", "README_deu.md", "README_zho.md", "README_jpn.md", "README_por.md")


class BaseTests(unittest.TestCase):
    def test_the_version_is_the_same_in_the_manifest_the_version_file_and_the_changelog(self) -> None:
        manifest = json.loads((ROOT / "eh3d.project.json").read_text(encoding="utf-8"))
        self.assertEqual((ROOT / "VERSION").read_text(encoding="utf-8").strip(), manifest["version"])
        newest = re.search(r"(?m)^## \[(\d[^\]]*)\]", (ROOT / "CHANGELOG.md").read_text(encoding="utf-8"))
        self.assertIsNotNone(newest)
        self.assertEqual(newest.group(1), manifest["version"])

    def test_the_manifest_names_the_folder_of_the_repository(self) -> None:
        manifest = json.loads((ROOT / "eh3d.project.json").read_text(encoding="utf-8"))
        self.assertEqual(manifest["name"], ROOT.name)

    def test_the_eight_readme_files_exist_and_show_the_version(self) -> None:
        version = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
        for name in README_FILES:
            text = (ROOT / name).read_text(encoding="utf-8")
            self.assertIn(f"`{version}`", text, name)

    def test_the_readmes_count_the_tests_that_exist(self) -> None:
        """The C++ cases of tests/ and the Python tests of tools/, as written in the source."""
        cases = sum(len(re.findall(r"(?m)^TEST(?:_CASE)?\(", path.read_text(encoding="utf-8"))) for path in (ROOT / "tests").glob("*.cpp"))
        python = sum(len(re.findall(r"(?m)^\s*(?:async )?def test_", path.read_text(encoding="utf-8"))) for path in (ROOT / "tools").glob("test_*.py"))
        total = cases + python
        for name in README_FILES:
            text = (ROOT / name).read_text(encoding="utf-8")
            self.assertIn(f"badge/Tests-{total}-", text, name)
            self.assertIn(f"| {total} |", text, name)
            self.assertGreaterEqual(len(re.findall(rf"(?<!\d){total}(?!\d)", text)), 5, name)


class NodeClaims(unittest.TestCase):
    def read(self, name):
        return (ROOT / name).read_text(encoding="utf-8")

    def test_the_wiring_guides_name_every_pin_that_a_pick_and_place_needs(self):
        for guide in sorted((ROOT / "docs").glob("WIRING_AND_FLASHING*.md")):
            text = guide.read_text(encoding="utf-8")
            for key in ("pin_blow_", "pin_uart_tx", "pin_motor_diag"):
                self.assertIn(key, text, f"{guide.name}: {key}")

    def test_the_manuals_describe_the_firmware_that_exists(self):
        for manual in sorted((ROOT / "docs").glob("USER_MANUAL*.md")):
            text = manual.read_text(encoding="utf-8")
            for word in ("/api/selftest", "8080", "esptool"):
                self.assertIn(word, text, f"{manual.name}: {word}")

    def test_a_new_image_is_confirmed_only_with_the_machine_part_running(self):
        main = self.read("main/app_main.cpp")
        self.assertIn("image_may_be_confirmed(", main)
        self.assertIn("parked_box().running", main)

    def test_the_setup_code_is_never_written_to_the_log_the_panel_shows(self):
        main = self.read("main/app_main.cpp")
        self.assertIn("setup_code()", main)
        self.assertNotRegex(main, r"ESP_LOG\w\([^;]*setup_code\(\)")

    def test_the_test_script_keeps_the_exit_code_of_a_failure(self):
        script = self.read("test.bat")
        self.assertNotIn("|| goto :end", script)
        self.assertIn("exit /b %CODE%", script)


if __name__ == "__main__":
    unittest.main()
