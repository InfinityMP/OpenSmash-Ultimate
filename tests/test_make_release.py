#!/usr/bin/env python3
"""Tests for tools/release/make_release.py: the release's manifest, and the audit that keeps game data out of a
release.

    python -I tests/test_make_release.py [-v]"""
import json
import os
import sys
import tempfile
import unittest
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools", "release"))
import make_release as M   # noqa: E402

COMMIT = "0123456789abcdef0123456789abcdef01234567"


class Release(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dist = self.tmp.name
        self.zip("opensmash-runtime-windows-avx2.zip", {"ssbu.exe": b"MZ", "isa.txt": b"avx2"})
        self.package("0.5.0")

    def package(self, ver):
        """the launchers' zips of version ver (Windows and Linux), the only ones in dist"""
        for n in os.listdir(self.dist):
            if M.RECOMPLAUNCHER.match(n):
                os.remove(os.path.join(self.dist, n))
        for system in M.RECOMPLAUNCHER_SYSTEMS:
            self.zip(f"OpenSmash-v{ver}-{system}-x64.zip", {"recomplauncher.json": b"{}", "tools/install_opensmash.ps1": b"#"})

    def tearDown(self):
        self.tmp.cleanup()

    def zip(self, name, entries):
        with zipfile.ZipFile(os.path.join(self.dist, name), "w") as z:
            for n, data in entries.items():
                z.writestr(n, data)

    def test_versions(self):
        self.assertEqual(M.version("v0.5.0"), "0.5.0")
        self.assertEqual(M.version("v0.5.0-rc.1"), "0.5.0-rc.1")
        for bad in ("main", "v0.4", "v04.0.0", "0.5.0.1"):
            with self.assertRaises(SystemExit):
                M.version(bad)

    def test_manifest(self):
        m = M.manifest(self.dist, "v0.5.0", COMMIT, lobby="lobby.example.org:39010", min_level=1)
        with open(os.path.join(self.dist, M.MANIFEST)) as f:
            self.assertEqual(json.load(f), m)
        self.assertEqual(m["version"], "0.5.0")
        self.assertNotIn("launcher", m)
        self.assertEqual(m["runtime"]["windows-avx2"]["sha256"], M.sha256(os.path.join(self.dist, "opensmash-runtime-windows-avx2.zip")))
        self.assertEqual((m["lobby"], m["min_client_level"]), ("lobby.example.org:39010", 1))
        for numbers in ("192.0.2.7:39421", "3232235777:39421", "localhost:39421"):   # (the official lobby is a DNS name)
            with self.assertRaises(SystemExit):
                M.manifest(self.dist, "v0.5.0", COMMIT, lobby=numbers)
        with open(os.path.join(self.dist, "SHA256SUMS")) as f:
            self.assertEqual(len(f.read().splitlines()), 3)   # (the runtime's zip and the launchers' two zips)

    def test_game_build(self):   # (0.6.0) optional: what the game's update does
        self.package("0.6.0")
        self.assertNotIn("game_build", M.manifest(self.dist, "v0.6.0", COMMIT))
        m = M.manifest(self.dist, "v0.6.0", COMMIT, game_build="recompile:10")
        self.assertEqual((m["game_build"], m["game_build_minutes"]), ("recompile", 10))
        m = M.manifest(self.dist, "v0.6.0", COMMIT, game_build="runtime")
        self.assertEqual(m["game_build"], "runtime")
        self.assertNotIn("game_build_minutes", m)
        for bad in ("rebuild", "recompile:0", "recompile:x", "recompile:1000", "none:5:5"):
            with self.assertRaises(SystemExit):
                M.manifest(self.dist, "v0.6.0", COMMIT, game_build=bad)
        with open(os.path.join(HERE, "..", "tools", "release", "game_build.txt")) as f:   # (the workflow's)
            M.game_build_arg(f.readline().strip())

    def test_package_required(self):
        """the launchers' zip of this very version: without it the next update takes the project out of the folders"""
        os.remove(os.path.join(self.dist, "OpenSmash-v0.5.0-Windows-x64.zip"))
        with self.assertRaises(SystemExit):
            M.manifest(self.dist, "v0.5.0", COMMIT)
        self.package("0.5.0")   # (every release is for Windows and Linux: one without the Linux zip is refused too)
        os.remove(os.path.join(self.dist, "OpenSmash-v0.5.0-Linux-x64.zip"))
        with self.assertRaises(SystemExit):
            M.manifest(self.dist, "v0.5.0", COMMIT)
        with open(os.path.join(self.dist, "OpenSmash.exe"), "wb") as f:   # (OpenSmash's launcher: not this fork's)
            f.write(b"MZ")
        self.package("0.5.0")
        with self.assertRaises(SystemExit):
            M.manifest(self.dist, "v0.5.0", COMMIT)

    def test_prerelease_only_testing(self):
        self.package("0.5.0-rc.1")
        with self.assertRaises(SystemExit):
            M.manifest(self.dist, "v0.5.0-rc.1", COMMIT)
        self.assertEqual(M.manifest(self.dist, "v0.5.0-rc.1", COMMIT, channel="testing")["channel"], "testing")

    def test_unknown_file_refused(self):
        with open(os.path.join(self.dist, "notes.txt"), "w") as f:
            f.write("x")
        with self.assertRaises(SystemExit):
            M.manifest(self.dist, "v0.5.0", COMMIT)

    def test_recomplauncher_zip(self):
        """the launchers' OpenSmash-vV-Windows-x64.zip: in SHA256SUMS and audited, not in the manifest; only this
        version's (v0.5.1 had none, and RecompLauncher's update took the project out of the players' folders)"""
        self.package("0.5.1")
        m = M.manifest(self.dist, "v0.5.1", COMMIT)
        self.assertNotIn("OpenSmash-v0.5.1-Windows-x64.zip", json.dumps(m))
        with open(os.path.join(self.dist, "SHA256SUMS")) as f:
            self.assertIn(M.sha256(os.path.join(self.dist, "OpenSmash-v0.5.1-Windows-x64.zip")) + "  OpenSmash-v0.5.1-Windows-x64.zip",
                          f.read().splitlines())
        with self.assertRaises(SystemExit):   # (another release's zip)
            M.manifest(self.dist, "v0.5.2", COMMIT)
        self.zip("OpenSmash-v0.5.1-Windows-x64.zip", {"recomplauncher.json": b"{}", "keys/prod.keys": b"x"})
        with self.assertRaises(SystemExit):   # (audited inside like the runtime's zips)
            M.manifest(self.dist, "v0.5.1", COMMIT)

    def test_audit_finds_game_data(self):
        self.zip("opensmash-runtime-windows-x86-64-v2.zip", {"main.nso": b"NSO0", "keys/prod.keys": b"x",
                                                           "a.txt": b"header_key = " + b"0" * 64})
        bad = M.audit([os.path.join(self.dist, "opensmash-runtime-windows-x86-64-v2.zip")])
        self.assertEqual(len(bad), 3, bad)
        with self.assertRaises(SystemExit):
            M.manifest(self.dist, "v0.5.0", COMMIT)


if __name__ == "__main__":
    unittest.main()
