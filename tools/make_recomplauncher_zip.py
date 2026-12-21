#!/usr/bin/env python3
"""The release's launcher package: OpenSmash-<tag>-Windows-x64.zip.

Infinity Launcher (and RecompLauncher, https://recomplauncher.com, whose recomplauncher.json format it is) installs a
release from a zip that has recomplauncher.json at its top. This zip is the project's source at the release's tag
(git archive) and recomplauncher.json, all at the top (no folder around them). recomplauncher.json gets the tag as
prepare's OPENSMASH_RELEASE_TAG, so the setup step builds the game the way a release install does
(tools/install_opensmash.ps1). The game it builds, build/ssbu.exe, is what the launcher starts: this fork has no
launcher program of its own (OpenSmash's OpenSmash.exe is not in it).

    python tools/make_recomplauncher_zip.py --tag v0.7.0 [--out dist] [--rev HEAD]

A release without it breaks the launchers' installs: an update from a release that had it to one that has not takes
away every file of the old zip the new release no longer has - the whole project, tools/install_opensmash.ps1 with it.
"""
import argparse
import io
import json
import pathlib
import shutil
import subprocess
import sys
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent.parent


def manifest(tag):
    """recomplauncher.json with the release tag in prepare's environment."""
    data = json.loads((ROOT / "recomplauncher.json").read_text(encoding="utf-8"))
    data["prepare"].setdefault("env", {})["OPENSMASH_RELEASE_TAG"] = tag
    return (json.dumps(data, indent=2) + "\n").encode("utf-8")


def build(tag, out, rev=None):
    """OpenSmash-<tag>-Windows-x64.zip in out: the source at rev (the tag when None) with the tag's recomplauncher.json
    at the top. Its path."""
    source = subprocess.run(["git", "-C", str(ROOT), "archive", "--format=zip", rev or tag], capture_output=True, check=True).stdout
    out = pathlib.Path(out)
    out.mkdir(parents=True, exist_ok=True)
    target = out / f"OpenSmash-{tag}-Windows-x64.zip"
    with zipfile.ZipFile(io.BytesIO(source)) as src, zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as dst:
        for info in src.infolist():
            if info.filename == "recomplauncher.json":
                continue
            dst.writestr(info, src.read(info))
        dst.writestr("recomplauncher.json", manifest(tag))
    # (the same project on Linux: its setup is recomplauncher-prepare.sh, its start play-infinity.sh. A copy under the
    # Linux name, so that the library's linux-x64 package names a Linux file)
    shutil.copyfile(target, out / f"OpenSmash-{tag}-Linux-x64.zip")
    return target


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--tag", required=True, help="the release tag (vX.Y.Z), also the source's git revision")
    ap.add_argument("--out", default=str(ROOT / "dist"), help="the folder the zip goes into (default dist)")
    ap.add_argument("--rev", help="the source's git revision when it is not the tag (the release workflow: HEAD, the tag's commit checked out)")
    a = ap.parse_args(argv)
    print(build(a.tag, a.out, a.rev))
    return 0


if __name__ == "__main__":
    sys.exit(main())
