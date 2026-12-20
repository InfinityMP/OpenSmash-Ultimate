/* What a game sends the lobby about a match, and reads of its answers: the fighters' keys, signed requests, the lobby
 * ticket, mastery points. Plain C on every OS; tests/test_lobby_reports.py checks it through tools/dev/lobbyreporttest.c.
 * (The names say "discord" because OpenSmash's Discord code was here; this fork has none.) */
#pragma once
#include <stddef.h>
#include <stdint.h>

/* A fighter's key (OpenSmash mastery points): its ui_chara_db name without "ui_chara_" - "mario", "ptrainer",
 * "miifighter" - by its save_no there, the GSP records' number; NULL: none. */
const char *discord_fighter_key(int kind);
/* Every key the game's ui_chara_db can hold for a playable fighter, i = 0, 1, ... until NULL: the select screen's
 * (discord_fighter_key's) and then the ones a fighter's other parts have (popo / nana, pzenigame / pfushigisou /
 * plizardon, eflame / elight ...). */
const char *discord_fighter_key_at(int i);
/* The fighter's number (discord_fighter_name's) a key belongs to, its other parts' too (pzenigame -> 37 Pokemon
 * Trainer); -1: none. */
int discord_fighter_of_key(const char *key);

/* ---- the lobby's GSP pages (tools/nex/board.py) ------------------------------------------------------------- */
void discord_sha256(const void *data, size_t n, uint8_t out[32]);
void discord_hmac_sha256(const void *key, size_t kn, const void *msg, size_t mn, uint8_t out[32]);
/* The player's id there: the first 16 hex digits of SHA-256("opensmash-player\n" + the NSA id's 16 hex digits). */
void discord_player_id(const char *nsa_hex, char out[17]);
/* A signed request's signature: hex HMAC-SHA256, key the NSA id's hex, over
 * "opensmash1\n<what>\n<player>\n<t>\n<payload>". */
void discord_sign(const char *nsa_hex, const char *what, const char *player, int64_t t, const char *payload, char out[65]);

/* (v0.5.0) the signed-in account's lobby ticket: SSBU_ONLINE_TICKET, else the file SSBU_ONLINE_TICKET_FILE names (the
 * launcher renews it while the game runs). 1 when there is one that can go in a header (printable ASCII, no control
 * character). A credential: it goes to an official lobby only. */
int discord_lobby_ticket(char *out, size_t cap);

/* ---- OpenSmash mastery points: GET /mastery/me on each region's lobby (with the ticket) ----------------------- */
#define DISCORD_MASTERY_MAX 160
typedef struct DiscordMastery {
    int answers;                         /* lobbies whose answer was read */
    int n;
    struct { char key[24]; long long points; int veteran; } f[DISCORD_MASTERY_MAX];
} DiscordMastery;
/* One lobby's answer, {"region", "account", "total", "fighters": [{"fighter", "points", "veteran", ...}]}, added to
 * *m: the points summed over the answers, the veteran bonus the largest of them. 1: read (m->answers counted). */
int discord_mastery_add(const char *json, DiscordMastery *m);
/* A fighter's mastery (discord_fighter_name's number; its other parts' keys too): the points summed + the largest
 * veteran bonus, into *out (0 for a fighter the answers do not list). 0: no answer read. */
int discord_mastery_of(const DiscordMastery *m, int kind, long long *out);
