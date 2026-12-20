"""This fork plays on the lobby Infinity Launcher names, and contacts nobody else: no OpenSmash server, no Discord, no
program of theirs put in place of the one built here. tools/dev/netcfgtest.c (tests/test_settings.py) checks how the
game behaves; this reads the source, so that a merge from upstream cannot bring any of it back unseen."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parent.parent
RUNTIME = [p for p in sorted((ROOT / 'runtime').rglob('*')) if p.suffix in ('.c', '.h', '.cpp', '.hpp', '.m', '.mm')]
THEIRS = re.compile(r'opensmashultimate\.com|recomps\.wtf|opensmash-lobby|supabase|denkishi', re.I)
# what may open a connection: the lobby's code, and the router's (UPnP)
NETWORK = {'hle_online.c', 'hle_rb_link.c', 'net_discord.c', 'net_relay.c', 'net_results.c', 'upnp.c'}


def code(path):
    """The file without its comments."""
    text = path.read_text(encoding='utf-8', errors='replace')
    return re.sub(r'/\*.*?\*/|(?<![:"])//[^\n]*', '', text, flags=re.S)


class OnlyInfinity(unittest.TestCase):
    def test_their_servers_are_named_only_to_be_refused(self):
        named = [(p.name, line.strip()) for p in RUNTIME for line in code(p).splitlines() if THEIRS.search(line)]
        self.assertEqual([n for n, _ in named], ['net_region.c'], named)
        self.assertTrue(named[0][1].startswith('static const char *const NOT_OURS[] = {'))

    def test_nothing_of_discord(self):
        for p in RUNTIME:
            self.assertNotRegex(code(p), r'(?i)discord_partner_sdk|discord-ipc|discord\.com|discord\.txt|RichPresence', p.name)
        for name in ('tools/discord_fetch.py', 'tools/online_files.py', 'runtime/macos/discord.c'):
            self.assertFalse((ROOT / name).exists(), name)

    def test_no_new_file_opens_connections(self):
        users = {p.name for p in RUNTIME
                 if re.search(r'\b(WinHttpOpen|InternetOpen\w?|URLDownloadToFile\w?|curl_easy_init|getaddrinfo)\(', code(p))}
        self.assertLessEqual(users, NETWORK)

    def test_the_program_is_the_one_built_here(self):
        for name in ('build_game.py', 'recomp.py', 'install_opensmash.ps1', 'runtime_fetch.py'):
            text = (ROOT / 'tools' / name).read_text(encoding='utf-8')
            self.assertNotRegex(text, r'SSBU_PREBUILT_RUNTIME|opensmash-runtime-windows', name)


if __name__ == '__main__':
    unittest.main()
