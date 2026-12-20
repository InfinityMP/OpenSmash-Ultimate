"""What a game sends the lobby about a match, and reads of its answers: tools/dev/lobbyreporttest.c over
runtime/net_discord_core.c. Skipped where there is no clang-cl."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'tools'))
sys.path.insert(0, str(ROOT / 'tests'))
import cc  # noqa: E402
from netproto import HAVE_LOBBY  # noqa: E402
if HAVE_LOBBY:   # (the game server's own checks, from the lobby server's checkout: tests/netproto.py)
    from nex import board  # noqa: E402
else:
    board = None

HAVE_CLANG = os.name == 'nt' and (os.path.exists(cc.CLANG) or shutil.which(cc.CLANG) is not None)
SOURCES = ['tools/dev/lobbyreporttest.c', 'runtime/net_discord_core.c']


@unittest.skipUnless(HAVE_CLANG, 'needs clang-cl (Windows)')
class LobbyReports(unittest.TestCase):
    def test_lobbyreporttest(self):
        out = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, out, ignore_errors=True)
        exe = os.path.join(out, 'lobbyreporttest.exe')
        r = subprocess.run([cc.CLANG, '/nologo', '/O1', *cc.BASE_CFLAGS, '/I', str(ROOT / 'runtime'),
                            *[str(ROOT / s) for s in SOURCES], '/Fe' + exe, '/Fo' + out + os.sep],
                           capture_output=True, text=True, cwd=out)
        self.assertEqual(r.returncode, 0, 'lobbyreporttest.c did not build:\n' + r.stdout + r.stderr)
        env = {k: v for k, v in os.environ.items() if not k.startswith('SSBU_')}
        r = subprocess.run([exe, out], capture_output=True, text=True, cwd=out, env=env, timeout=60)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn(' 0 failed', r.stdout)
        # the game's signed request is the one the lobby's game server checks
        line = next(x for x in r.stdout.splitlines() if x.startswith('sign '))
        _, player, sig = line.split()
        nsa = '00000000000000a1'
        if board is not None:
            self.assertEqual(player, board.player_id(nsa))
            self.assertEqual(sig, board.signature(nsa, 'profile', player, 1763300000, 'Nelly\nab12'))


if __name__ == '__main__':
    unittest.main()
