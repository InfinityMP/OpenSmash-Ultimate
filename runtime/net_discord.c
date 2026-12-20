/* The player's OpenSmash mastery points, from the lobby this game plays on (net_discord.h). This file was Discord's
 * Social SDK in the game: that is gone from this fork, which speaks to the lobby it is told and to nobody else. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "net_discord.h"

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")

#include "net.h"

static char *http_get(const wchar_t *host, INTERNET_PORT port, int secure, const wchar_t *path, const wchar_t *headers, size_t cap) {
    HINTERNET s = WinHttpOpen(L"OpenSmash", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0), c = NULL, r = NULL;
    char *buf = NULL;
    size_t got = 0;
    if (!s) return NULL;
    WinHttpSetTimeouts(s, 5000, 5000, 5000, 10000);
    if ((c = WinHttpConnect(s, host, port, 0)) &&
        (r = WinHttpOpenRequest(c, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0)) &&
        WinHttpSendRequest(r, headers ? headers : WINHTTP_NO_ADDITIONAL_HEADERS, headers ? (DWORD)-1L : 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(r, NULL)) {
        DWORD status = 0, sl = sizeof status;
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &sl, WINHTTP_NO_HEADER_INDEX);
        if (status == 200 && (buf = malloc(cap + 1))) {
            DWORD n = 0;
            while (got < cap && WinHttpReadData(r, buf + got, (DWORD)(cap - got), &n) && n) got += n;
            buf[got] = 0;
        }
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
    return buf;
}
/* "host:port" as WinHTTP wants it: the host in `whost` (256), the port returned; 0 when it is not one */
static int lobby_host(const char *lobby, wchar_t *whost) {
    char host[256];
    snprintf(host, sizeof host, "%s", lobby);
    char *colon = strrchr(host, ':');
    int port = colon ? atoi(colon + 1) : 0;
    if (!colon || colon == host || port <= 0 || port > 65535) return 0;
    *colon = 0;
    return MultiByteToWideChar(CP_UTF8, 0, host, -1, whost, 256) ? port : 0;
}

/* GET /mastery/me with the ticket, which goes to the lobby alone: it is a credential. */
int discord_mastery_fetch(DiscordMastery *out) {
    char ticket[400], head[640], lobby[256];
    wchar_t whead[640], whost[256];
    int port;
    memset(out, 0, sizeof *out);
    if (!net_configured() || !net_lobby_told(lobby, sizeof lobby) || !(port = lobby_host(lobby, whost)) ||
        !discord_lobby_ticket(ticket, sizeof ticket)) return 0;
    snprintf(head, sizeof head, "X-OpenSmash-Ticket: %s\r\n", ticket);
    if (!MultiByteToWideChar(CP_UTF8, 0, head, -1, whead, 640)) return 0;
    char *json = http_get(whost, (INTERNET_PORT)port, 0, L"/mastery/me", whead, 256 * 1024);
    if (json && !discord_mastery_add(json, out)) fprintf(stderr, "[mastery] %s's /mastery/me: not an answer as known\n", lobby);
    free(json);
    return out->answers > 0;
}
#else
int discord_mastery_fetch(DiscordMastery *out) { memset(out, 0, sizeof *out); return 0; }   /* (no mastery data off Windows: no rollback) */
#endif
