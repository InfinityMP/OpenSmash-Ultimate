"""recomplauncher.json (RecompLauncher, #543): what it names exists, the release zip carries the release tag and the
whole project, and the release workflow makes it."""
import json
import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import make_recomplauncher_zip  # noqa: E402


class RecompLauncherManifest(unittest.TestCase):
    def setUp(self):
        self.data = json.loads((ROOT / "recomplauncher.json").read_text(encoding="utf-8"))

    def test_format_and_inputs(self):
        self.assertEqual(self.data["format"], 1)
        ids = {i["id"] for i in self.data["inputs"]}
        self.assertEqual(ids, {"game", "prodkeys", "titlekeys"})
        for i in self.data["inputs"]:
            if "shared" in i:
                self.assertEqual(i["role"], "key")
                self.assertNotIn("formats", i)

    def test_programs_are_in_the_release(self):
        self.assertTrue((ROOT / self.data["prepare"]["program"][0]).is_file())
        self.assertTrue((ROOT / "tools" / "recomplauncher_prepare.ps1").is_file())
        # Linux: the launcher runs the first program of each list that exists, so Windows' come first
        self.assertEqual(self.data["prepare"]["program"], ["recomplauncher-prepare.cmd", "recomplauncher-prepare.sh"])
        self.assertTrue((ROOT / "recomplauncher-prepare.sh").is_file())
        self.assertTrue((ROOT / "play-infinity.sh").is_file())
        # (the game itself, which the setup builds: this fork has no launcher program of its own)
        self.assertEqual(self.data["start"]["program"], ["build/ssbu.exe", "play-infinity.sh"])
        # (set up: the marker both setups write once the game is built, on Windows and Linux alike)
        self.assertIn("{install}/build/infinity_ready.txt", self.data["prepare"]["done"])
        self.assertEqual(self.data["start"]["args"], ["dump/modules", "--status", "30", "--online"])
        for arg in self.data["prepare"]["args"]:
            if arg.startswith("{input:"):
                self.assertIn(arg[7:-1], {i["id"] for i in self.data["inputs"]})

    def test_an_update_rebuilds_without_the_game_files(self):
        # (the launcher then leaves out the paths and keeps the bare flags: each setup reads them, and stops with what to
        # do when dump/ has nothing of the game's)
        self.assertIs(self.data["prepare"]["keeps_copy"], True)
        args = [a for a in self.data["prepare"]["args"] if not a.startswith("{input:")]
        self.assertEqual(args, ["-Game", "-ProdKeys", "-TitleKeys"])
        runs = []
        if shutil.which("powershell"):
            runs.append(("tools/recomplauncher_prepare.ps1",
                         ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File"]))
        bash = shutil.which("bash") if sys.platform != "win32" else None
        if bash:
            runs.append(("recomplauncher-prepare.sh", [bash]))
        if not runs:
            self.skipTest("neither PowerShell nor bash")
        for script, run in runs:
            with self.subTest(script), tempfile.TemporaryDirectory() as tmp:
                copy = pathlib.Path(tmp, script)
                copy.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy(ROOT / script, copy)
                done = subprocess.run(run + [str(copy)] + args + ["-AcceptLicense", "-DryRun"], cwd=tmp,
                                      capture_output=True, text=True, timeout=120, stdin=subprocess.DEVNULL)
                self.assertNotEqual(done.returncode, 0)
                self.assertIn("Press Set up again in Infinity Launcher and choose the game files", done.stderr)
                self.assertNotIn("unknown argument", done.stderr)

    def test_licence_is_never_ticked_for_the_player(self):
        option = self.data["prepare"]["options"][0]
        self.assertIn("license", option)
        self.assertTrue(option["license"]["url"].startswith("https://"))
        self.assertEqual(option["args"], ["-AcceptLicense"])

    def test_zip_manifest_has_the_tag(self):
        data = json.loads(make_recomplauncher_zip.manifest("v9.9.9"))
        self.assertEqual(data["prepare"]["env"]["OPENSMASH_RELEASE_TAG"], "v9.9.9")



class RecompLauncherZip(unittest.TestCase):
    """OpenSmash-<tag>-Windows-x64.zip: what Infinity Launcher installs, and what its update compares the next release
    with. A release without it took every file of the old zip out of the players' folders (v0.5.1)."""

    def test_layout(self):
        if shutil.which("git") is None or subprocess.run(["git", "-C", str(ROOT), "rev-parse", "HEAD"], capture_output=True).returncode != 0:
            self.skipTest("no git checkout")
        with tempfile.TemporaryDirectory() as tmp:
            out = make_recomplauncher_zip.build("v9.9.9", pathlib.Path(tmp) / "dist", rev="HEAD")
            self.assertEqual(out.name, "OpenSmash-v9.9.9-Windows-x64.zip")
            # Linux: the same project without Windows' setup program, which the launcher would run first (#Linux 0.7.1)
            with zipfile.ZipFile(out.parent / "OpenSmash-v9.9.9-Linux-x64.zip") as z:
                linux = set(z.namelist())
            with zipfile.ZipFile(out) as z:
                windows = set(z.namelist())
            self.assertEqual(windows - linux, {"recomplauncher-prepare.cmd"})
            self.assertEqual(linux - windows, set())
            for program in ("recomplauncher-prepare.sh", "play-infinity.sh", "tools/recomplauncher_prepare.ps1",
                            "tools/install_opensmash.ps1"):   # (the last two: the library's proof files, in both)
                self.assertIn(program, linux)
            with zipfile.ZipFile(out) as z:
                names = z.namelist()
                # (at the top, no folder around them: RecompLauncher's game folder is the project)
                for top in ("recomplauncher.json", "tools/install_opensmash.ps1", "recomplauncher-prepare.cmd",
                            "tools/recomplauncher_prepare.ps1", "recomplauncher-prepare.sh", "play-infinity.sh",
                            "install-opensmash.sh", "tools/linux/install_linux.py", "runtime/"):
                    self.assertTrue(any(n == top or n.startswith(top) for n in names), top)
                self.assertNotIn("OpenSmash.exe", names)
                self.assertEqual(names.count("recomplauncher.json"), 1)
                data = json.loads(z.read("recomplauncher.json"))
                self.assertEqual(data["prepare"]["env"]["OPENSMASH_RELEASE_TAG"], "v9.9.9")
                # (the player's own: never in it, so an update never replaces or takes them)
                for own in ("save/", "miis/", "build/"):
                    self.assertFalse(any(n.startswith(own) for n in names), own)

    def test_release_workflow_makes_it(self):
        flow = (ROOT / ".github" / "workflows" / "release.yml").read_text(encoding="utf-8")
        draft = flow[flow.index("\n  draft:"):]
        step = draft.index("tools/make_recomplauncher_zip.py")
        self.assertNotIn("--exe", draft[step:step + 300])
        self.assertIn("--out dist", draft[step:step + 300])
        self.assertLess(step, draft.index("make_release.py manifest"))   # (audited and in SHA256SUMS with the rest)


if __name__ == "__main__":
    unittest.main()
