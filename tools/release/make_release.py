#!/usr/bin/env python3
"""OpenSmash releases (v0.5.0 on): the pieces .github/workflows/release.yml puts together. Nothing here comes from
the game, and the audit checks that every file of a release holds none of it either.

    python tools/release/make_release.py version vX.Y.Z[-pre]       the tag's version, checked (prints it; exit 1 if not one)
    python tools/release/make_release.py audit FILE...              no Switch game file, key or key line in any file or zip entry
    python tools/release/make_release.py manifest DIST --version V --commit SHA [--channel stable|testing]
                                        [--lobby HOST:PORT] [--min-client-level N]
                                                                    (--lobby: an override, every install of the release
                                                                    plays on that one server; without it the players'
                                                                    server region decides, runtime/net_region.c)
                                                                    DIST/opensmash-release.json and DIST/SHA256SUMS from the
                                                                    files in DIST (opensmash-runtime-*.zip, and the launchers'
                                                                    OpenSmash-vV-Windows-x64.zip, required: in SHA256SUMS only)

The manifest: the release's version and commit, every runtime zip with its SHA-256, the official lobby and the lowest
online level it lets in (runtime/net.h NET_CLIENT_LEVEL). (OpenSmash's launcher, OpenSmash.exe, read it; this fork has
no launcher of its own: Infinity Launcher installs the release from its zip and starts build/ssbu.exe.)
Standard library only."""
import argparse
import hashlib
import importlib.util
import json
import os
import re
import sys
import tarfile
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
MANIFEST = "opensmash-release.json"
SEMVER = re.compile(r"^v?(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)(-[0-9A-Za-z]+(\.[0-9A-Za-z]+)*)?$")
# what a release may hold, by its file name: the runtime's zips (tools/runtime_fetch.py's names), and the zip below.
RUNTIME = re.compile(r"^opensmash-runtime-(windows|linux|macos)-([a-z0-9-]+)\.zip$")
# The launchers' package (tools/make_recomplauncher_zip.py): the project and recomplauncher.json, what Infinity Launcher
# installs. Audited and in SHA256SUMS like the rest, not in the manifest; only the release's own version, and required:
# a release without it takes the project out of the players' folders at their next update (v0.5.1).
# One for each system, the same project under each name: every release is for Windows and Linux.
RECOMPLAUNCHER = re.compile(r"^OpenSmash-v(.+)-(Windows|Linux)-x64\.zip$")
RECOMPLAUNCHER_SYSTEMS = ("Windows", "Linux")


def _audit_rules():
    """SWITCH_TYPES, KEY_NAME, KEY_LINE of .github/scripts/check_no_game_data.py (one list of what is game data)."""
    path = os.path.join(ROOT, ".github", "scripts", "check_no_game_data.py")
    spec = importlib.util.spec_from_file_location("check_no_game_data", path)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m.SWITCH_TYPES, m.KEY_NAME, m.KEY_LINE


def version(tag):
    m = SEMVER.match(tag.strip())
    if not m:
        raise SystemExit(f"{tag!r} is not a release version (vMAJOR.MINOR.PATCH or vMAJOR.MINOR.PATCH-pre)")
    return tag.strip().lstrip("v")


def audit(files):
    """Problems found: a game file type, a key file, a key line, in a file or in any entry of a zip."""
    types, key_name, key_line = _audit_rules()
    bad = []

    def look(name, data):
        low = name.lower().replace("\\", "/")
        if os.path.splitext(low)[1] in types:
            bad.append(f"{name}: a Switch game file type")
        if key_name.search(low):
            bad.append(f"{name}: a key or ticket file")
        if data is not None and key_line.search(data):
            bad.append(f"{name}: console key lines")

    for f in files:
        with open(f, "rb") as h:
            data = h.read()
        look(os.path.basename(f), data)
        if zipfile.is_zipfile(f):
            with zipfile.ZipFile(f) as z:
                for e in z.infolist():
                    if e.is_dir():
                        continue
                    if ".." in e.filename.replace("\\", "/").split("/") or e.filename.startswith(("/", "\\")):
                        bad.append(f"{f}!{e.filename}: an unsafe path")
                    look(f"{os.path.basename(f)}!{e.filename}", z.read(e) if e.file_size <= 64 << 20 else None)
        elif f.endswith((".tar.gz", ".tgz")):   # (the Linux and macOS launchers)
            try:
                with tarfile.open(f, "r:gz") as t:
                    for e in t.getmembers():
                        name = e.name.replace("\\", "/")
                        if name.startswith("/") or ".." in name.split("/"):
                            bad.append(f"{f}!{e.name}: an unsafe path")
                        if e.issym() or e.islnk() or not (e.isfile() or e.isdir()):
                            bad.append(f"{f}!{e.name}: not a plain file")
                        if e.isfile():
                            with t.extractfile(e) as h:
                                look(f"{os.path.basename(f)}!{e.name}", h.read() if e.size <= 64 << 20 else None)
            except tarfile.TarError as err:
                bad.append(f"{f}: not a readable .tar.gz ({err})")
    return bad


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


GAME_BUILDS = ("none", "runtime", "recompile")


def game_build_arg(text):
    """--game-build KIND[:MINUTES] (0.6.0, optional): what the game's update from the release before does, said at once by the
    launcher's start screen; MINUTES = a recompile's time on a 6-core PC (tools/release/game_build.txt in the workflow)"""
    kind, _, minutes = (text or "").strip().partition(":")
    if kind not in GAME_BUILDS or (minutes and not re.fullmatch(r"[1-9]\d{0,2}", minutes)):
        raise SystemExit("--game-build: none, runtime or recompile[:MINUTES]")
    return kind, int(minutes) if minutes else 0


def manifest(dist, ver, commit, channel="stable", lobby=None, min_level=0, game_build=None):
    if not re.fullmatch(r"[0-9a-f]{40}", commit or ""):
        raise SystemExit("--commit: the release's full commit (40 hex)")
    ver = version(ver)
    if channel == "stable" and "-" in ver:
        raise SystemExit(f"{ver} is a pre-release: it can only go to the testing channel")
    if lobby is not None and not re.fullmatch(r"[A-Za-z0-9.-]{1,200}:\d{1,5}", lobby):
        raise SystemExit("--lobby: HOST:PORT")
    if lobby is not None and (re.fullmatch(r"[0-9.]+", lobby.rsplit(":", 1)[0]) or "." not in lobby):
        raise SystemExit("--lobby: a DNS name, not an address in numbers (the server behind the name can move)")
    m = {"schema": 1, "version": ver, "commit": commit, "channel": channel, "runtime": {}}
    if lobby:
        m["lobby"] = lobby
    if min_level:
        m["min_client_level"] = int(min_level)
    if game_build:
        kind, minutes = game_build_arg(game_build)
        m["game_build"] = kind
        if minutes and kind == "recompile":
            m["game_build_minutes"] = minutes
    sums, package = [], set()
    for name in sorted(os.listdir(dist)):
        path = os.path.join(dist, name)
        if not os.path.isfile(path) or name in (MANIFEST, "SHA256SUMS") or name.endswith(".sha256"):
            continue
        digest = sha256(path)
        sums.append(f"{digest}  {name}")
        if RUNTIME.match(name):
            os_, isa = RUNTIME.match(name).groups()
            m["runtime"][f"{os_}-{isa}"] = {"file": name, "sha256": digest}
        elif RECOMPLAUNCHER.match(name):
            if RECOMPLAUNCHER.match(name).group(1) != ver:
                raise SystemExit(f"{name}: the launchers' zip of another version (this release is {ver})")
            package.add(RECOMPLAUNCHER.match(name).group(2))
        else:
            raise SystemExit(f"{name}: not a file a release holds (the runtime's zips, the launchers' zips)")
    for system in RECOMPLAUNCHER_SYSTEMS:
        if system not in package:
            raise SystemExit(f"{dist}: no OpenSmash-v{ver}-{system}-x64.zip (tools/make_recomplauncher_zip.py)")
    problems = audit([os.path.join(dist, n) for n in sorted(os.listdir(dist)) if os.path.isfile(os.path.join(dist, n))])
    if problems:
        raise SystemExit("game data in the release, not made:\n  " + "\n  ".join(problems))
    with open(os.path.join(dist, MANIFEST), "w", encoding="utf-8", newline="\n") as f:
        json.dump(m, f, indent=2)
        f.write("\n")
    with open(os.path.join(dist, "SHA256SUMS"), "w", encoding="ascii", newline="\n") as f:
        f.write("\n".join(sums) + "\n")
    return m


def main(argv=None):
    a = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = a.add_subparsers(dest="cmd", required=True)
    v = sub.add_parser("version")
    v.add_argument("tag")
    au = sub.add_parser("audit")
    au.add_argument("files", nargs="+")
    m = sub.add_parser("manifest")
    m.add_argument("dist")
    m.add_argument("--version", required=True)
    m.add_argument("--commit", required=True)
    m.add_argument("--channel", choices=("stable", "testing"), default="stable")
    m.add_argument("--lobby")
    m.add_argument("--min-client-level", type=int, default=0)
    m.add_argument("--game-build", help="none, runtime or recompile[:MINUTES] (optional)")
    o = a.parse_args(argv)
    if o.cmd == "version":
        print(version(o.tag))
    elif o.cmd == "audit":
        bad = audit(o.files)
        for b in bad:
            print(b)
        if bad:
            return 1
        print(f"audit: {len(o.files)} file(s), no game data")
    elif o.cmd == "manifest":
        r = manifest(o.dist, o.version, o.commit, o.channel, o.lobby, o.min_client_level, o.game_build)
        print(json.dumps(r, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
