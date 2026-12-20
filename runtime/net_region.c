/* The lobby this game plays on (net.h): the one it is told, and no other. Infinity Launcher names it in
 * SSBU_OFFICIAL_LOBBY ("host:port"); config/official_lobby.txt does the same for a game started by hand. There is none
 * built in: with neither, the game is offline.
 *
 * OpenSmash's own servers are never contacted from this fork: their names stand here, in NOT_OURS, only to be refused.
 * In settings an OpenSmash game wrote they mean the lobby this game is told, as "auto" does. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "net.h"
#include "settings.h"

static const char *const NOT_OURS[] = {"opensmashultimate.com", "recomps.wtf", "opensmash-lobby.duckdns.org"};

int net_not_ours(const char *where) {
    char host[256];
    snprintf(host, sizeof host, "%s", where ? where : "");
    host[strcspn(host, ":/ \t")] = 0;
    size_t n = strlen(host);
    while (n && host[n - 1] == '.') host[--n] = 0;   /* ("name." is the same name) */
    for (int i = 0; i < (int)(sizeof NOT_OURS / sizeof *NOT_OURS); i++) {
        size_t k = strlen(NOT_OURS[i]);
        if (n >= k && !_stricmp(host + n - k, NOT_OURS[i]) && (n == k || host[n - k - 1] == '.')) return 1;
    }
    return 0;
}

int net_lobby_told(char *out, int cap) {
    const char *e = getenv("SSBU_OFFICIAL_LOBBY");
    char line[256], host[256] = "";
    if (e && *e) snprintf(host, sizeof host, "%s", e);
    else if (settings_line_read("config/official_lobby.txt", line, sizeof line)) sscanf(line, "%255s", host);
    if (net_not_ours(host)) host[0] = 0;
    snprintf(out, (size_t)cap, "%s", host);
    return host[0] != 0;
}

/* (once: the lobby stays the same until the game ends) */
static char lobby_now[256];
static BOOL CALLBACK lobby_once(PINIT_ONCE once, void *param, void **ctx) {
    (void)once; (void)param; (void)ctx;
    if (net_lobby_told(lobby_now, sizeof lobby_now)) fprintf(stderr, "[net] the lobby: %s\n", lobby_now);
    else fprintf(stderr, "[net] no lobby was named (SSBU_OFFICIAL_LOBBY): offline. Start the game from Infinity Launcher to play online\n");
    return TRUE;
}
const char *net_official_lobby(void) {
    static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
    InitOnceExecuteOnce(&once, lobby_once, NULL, NULL);
    return lobby_now;
}
