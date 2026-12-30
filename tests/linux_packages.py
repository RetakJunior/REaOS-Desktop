# SPDX-License-Identifier: EUPL-1.2
"""Exercise the Linux package importer without running an application."""
from pathlib import Path
import runpy
import shutil
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

SCRIPTS = Path(__file__).resolve().parents[1] / "scripts"
sys.path.insert(0, str(SCRIPTS))
apps = runpy.run_path(str(SCRIPTS / "linux-apps.py"))


class DesktopImport(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name) / "image"
        self.pkg = Path(tmp.name) / "pkg"
        self.entry = self.pkg / "usr/share/applications/sample.desktop"
        self.entry.parent.mkdir(parents=True)
        self.binary = self.pkg / "usr/bin/sample"
        self.binary.parent.mkdir(parents=True)
        shutil.copy("/usr/bin/true", self.binary)
        (self.root / "usr/bin").mkdir(parents=True)
        (self.root / "usr/share").mkdir()
        self.menu = ET.fromstring("<RootMenu><Exit/></RootMenu>")

    def add(self, command, terminal="false"):
        self.entry.write_text("[Desktop Entry]\nName=A & B\nType=Application\n"
                              f"Terminal={terminal}\nExec={command}\n")
        apps["import_desktop"](self.pkg, self.root, self.entry.name, self.menu)

    def test_import(self):
        self.add("/usr/bin/sample %F")
        self.assertEqual(self.menu[0].text, "/usr/bin/sample")
        self.assertEqual(ET.fromstring(ET.tostring(self.menu))[0].get("label"), "A & B")
        self.assertEqual(self.menu[1].tag, "Exit")
        self.assertEqual((self.root / "usr/bin/sample").read_bytes(), self.binary.read_bytes())
        with self.assertRaises(ValueError):
            self.add("sample")

    def test_reject_unsupported_commands(self):
        for command in ("sample --options", "/tmp/sample", "../sample", "sample && true",
                        "sh -c sample", "sample %i", "sample %F %f"):
            with self.subTest(command=command), self.assertRaises(ValueError):
                self.add(command)
        with self.assertRaises(ValueError):
            self.add("sample", terminal="true")
        self.assertEqual(len(self.menu), 1)

    def test_reject_non_elf(self):
        self.binary.write_bytes(b"#!/bin/sh\n")
        with self.assertRaises(ValueError):
            self.add("sample")

    def test_catalog(self):
        names = set()
        for url, meta in apps["PACKAGES"].items():
            name = apps["package_name"](url)
            self.assertNotIn(name, names)
            names.add(name)
            self.assertRegex(meta["sha256"], r"^[a-f0-9]{64}$")
            self.assertRegex(url, r"^pool/(main|universe)/.+_(amd64|all)\.deb$")


if __name__ == "__main__":
    unittest.main()
