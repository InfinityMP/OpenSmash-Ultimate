#!/usr/bin/env python3
"""Download a file of a release on GitHub, and read its SHA256SUMS: what tools/glslang_lib.py needs for the Vulkan
renderer's shader translator. Only the standard library is used.

(It also put OpenSmash's own prebuilt ssbu.exe into a build. Not in this fork: that program plays on OpenSmash's
servers. The program is always the one built here.)
"""
import os
import sys
import urllib.request
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # (msvc_deps, glslang_lib: also under python -P)

REPO = "OpenSmash-Ultimate/OpenSmash-Ultimate"
URL = "https://github.com/" + REPO + "/releases/download/{tag}/{name}"


class Error(Exception):
    pass


def download(url):
    if not url.startswith("https://github.com/"):
        raise Error(f"not a GitHub address: {url}")
    try:
        with urllib.request.urlopen(url, timeout=60) as r:
            return r.read()
    except OSError as e:   # (Python refused the certificate: through curl.exe, Windows' own HTTPS - msvc_deps.cert_refused)
        import msvc_deps
        if not msvc_deps.cert_refused(e):
            raise
        try:
            return msvc_deps.curl_get(url)
        except msvc_deps.Failed as f:
            raise Error(str(f))


def sums(text):
    out = {}
    for line in text.splitlines():
        parts = line.split()
        if len(parts) == 2 and len(parts[0]) == 64:
            out[parts[1].lstrip("*")] = parts[0].lower()
    return out
