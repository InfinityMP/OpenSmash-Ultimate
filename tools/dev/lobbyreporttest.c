/* Offline checks of what a game sends the lobby about a match, and reads of its answers (runtime/net_discord_core.c):
 * the fighters' keys, SHA-256 / HMAC and the signed requests, GET /mastery/me, the lobby ticket.
 * tests/test_lobby_reports.py builds and runs it; exit code 0 when every check passes. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../runtime/net_discord_core.h"

static int failures, checks;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void names(void) {
    char g[24];
    /* (OpenSmash mastery points: the keys, ui_chara_db's names without "ui_chara_", by the same numbers) */
    CHECK(!strcmp(discord_fighter_key(0), "mario") && !strcmp(discord_fighter_key(37), "ptrainer") && !strcmp(discord_fighter_key(16), "ice_climber"), "keys");
    CHECK(!strcmp(discord_fighter_key(71), "miifighter") && !strcmp(discord_fighter_key(72), "miiswordsman") && !strcmp(discord_fighter_key(73), "miigunner"), "keys: the Miis");
    CHECK(!strcmp(discord_fighter_key(29), "gamewatch") && !strcmp(discord_fighter_key(83), "element") && !strcmp(discord_fighter_key(85), "trail"), "keys (2)");
    CHECK(!discord_fighter_key(-1) && !discord_fighter_key(86), "keys: not playable");
    int all = 0;
    for (int i = 0; discord_fighter_key_at(i); i++) all++;
    CHECK(all == 86 + 14, "every key: %d", all);
    CHECK(discord_fighter_of_key("pzenigame") == 37 && discord_fighter_of_key("ptrainer") == 37 && discord_fighter_of_key("nana") == 16, "a fighter's parts");
    CHECK(discord_fighter_of_key("elight_first") == 83 && discord_fighter_of_key("trail") == 85 && discord_fighter_of_key("mario") == 0, "a fighter's parts (2)");
    CHECK(discord_fighter_of_key("flame_first") == 83 && discord_fighter_of_key("light_first") == 83, "Pyra / Mythra as the records name them");
    CHECK(discord_fighter_of_key("nope") == -1 && discord_fighter_of_key("") == -1 && discord_fighter_of_key(NULL) == -1, "not a key");
}

/* (OpenSmash mastery points) GET /mastery/me of two regions, summed: points added, the veteran bonus the largest */
static void mastery(void) {
    static DiscordMastery m;
    long long v = -1;
    memset(&m, 0, sizeof m);
    CHECK(!discord_mastery_of(&m, 0, &v) && v == 0, "no answer: not known");
    const char *eu = "{\"region\":\"eu\",\"account\":\"0a1b\",\"total\":2460,\"fighters\":[{\"fighter\":\"mario\",\"points\":460,"
                     "\"veteran\":1000,\"games\":4,\"wins\":2,\"last_at\":1763700000},{\"fighter\":\"pzenigame\",\"points\":100,\"veteran\":0},"
                     "{\"fighter\":\"BAD key\",\"points\":5},{\"fighter\":\"ptrainer\",\"points\":50,\"veteran\":1000}]}";
    const char *na = "{\"region\":\"na-east\",\"fighters\":[{\"points\":30,\"fighter\":\"mario\",\"veteran\":1000},{\"fighter\":\"fox\",\"points\":7000000000}]}";
    CHECK(discord_mastery_add(eu, &m) && m.answers == 1 && m.n == 3, "a region's answer: %d answers, %d fighters", m.answers, m.n);
    CHECK(discord_mastery_add(na, &m) && m.answers == 2 && m.n == 4, "and another: %d answers, %d fighters", m.answers, m.n);
    CHECK(discord_mastery_of(&m, 0, &v) && v == 460 + 30 + 1000, "Mario: the points summed, one veteran bonus: %lld", v);
    CHECK(discord_mastery_of(&m, 37, &v) && v == 100 + 50 + 1000, "Pokemon Trainer: its Pokemon too: %lld", v);
    CHECK(discord_mastery_of(&m, 7, &v) && v == 1000000000, "Fox: kept within bounds: %lld", v);
    CHECK(discord_mastery_of(&m, 42, &v) && v == 0, "a fighter not listed: 0 (known)");
    CHECK(!discord_mastery_add("{\"fighters\":[{\"fighter\":\"mario\",\"points\":5}", &m) && m.answers == 2 && discord_mastery_of(&m, 0, &v) && v == 1490,
          "an answer cut short adds nothing");
    CHECK(!discord_mastery_add("{\"error\":\"no ticket\"}", &m) && !discord_mastery_add("[]", &m) && !discord_mastery_add(NULL, &m) && m.answers == 2, "not an answer");
    CHECK(discord_mastery_add("{\"region\":\"eu\",\"fighters\":[]}", &m) && m.answers == 3, "an account with no points yet");
}

/* the lobby ticket (SSBU_ONLINE_TICKET): a header's worth of printable text */
static void ticket(void) {
    char t[400];
    _putenv("SSBU_ONLINE_TICKET=00000000-0000-4000-8000-000000000001|Nelly N|1900000000.ab12  ");
    CHECK(discord_lobby_ticket(t, sizeof t) && !strcmp(t, "00000000-0000-4000-8000-000000000001|Nelly N|1900000000.ab12"), "a ticket, trailing spaces off: %s", t);
    _putenv("SSBU_ONLINE_TICKET=a\x01b");
    CHECK(!discord_lobby_ticket(t, sizeof t) && !t[0], "a control character: none");
    _putenv("SSBU_ONLINE_TICKET=");
    CHECK(!discord_lobby_ticket(t, sizeof t), "no ticket");
}

static void tohex(const uint8_t *b, size_t n, char *out) { for (size_t i = 0; i < n; i++) sprintf(out + 2 * i, "%02x", b[i]); }

static void hashing(void) {
    uint8_t h[32];
    char x[65];
    discord_sha256("", 0, h); tohex(h, 32, x);
    CHECK(!strcmp(x, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"), "SHA-256 of nothing: %s", x);
    discord_sha256("abc", 3, h); tohex(h, 32, x);
    CHECK(!strcmp(x, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"), "SHA-256 abc: %s", x);
    const char *two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";   /* (two blocks with the padding) */
    discord_sha256(two, strlen(two), h); tohex(h, 32, x);
    CHECK(!strcmp(x, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"), "SHA-256, 56 bytes: %s", x);
    discord_hmac_sha256("Jefe", 4, "what do ya want for nothing?", 28, h); tohex(h, 32, x);
    CHECK(!strcmp(x, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"), "HMAC (RFC 4231, case 2): %s", x);
    uint8_t key[131];
    memset(key, 0xaa, sizeof key);
    const char *big = "Test Using Larger Than Block-Size Key - Hash Key First";
    discord_hmac_sha256(key, sizeof key, big, strlen(big), h); tohex(h, 32, x);
    CHECK(!strcmp(x, "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54"), "HMAC, a long key (case 6): %s", x);
    /* (printed for tests/test_discord.py, which checks them against the lobby's board.py) */
    char player[17], sig[65], acct[17];
    discord_player_id("00000000000000a1", player);
    discord_sign("00000000000000a1", "profile", player, 1763300000, "Nelly\nab12", sig);
    printf("sign %s %s\n", player, sig);
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : ".";
    names();
    hashing();
    mastery();
    ticket();
    printf("%d checks, %d failed\n", checks, failures);
    return failures != 0;
}
