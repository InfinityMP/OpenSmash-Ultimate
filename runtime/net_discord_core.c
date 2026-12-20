/* What a game sends the lobby about a match, and reads of its answers (net_discord_core.h). */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "net_discord_core.h"

/* ---- fighters ---------------------------------------------------------------------------- */
/* The fighters' ui_chara_db names without "ui_chara_", by the game's save_no in ui_chara_db (DataStore 82's u8): the select
 * screen's (tools/dev/pipeline_sweep.py's list, tools/modmanager/describe.py's names) */
static const char *const KEYS[] = {
    "mario", "donkey", "link", "samus", "samusd", "yoshi", "kirby", "fox", "pikachu", "luigi",
    "ness", "captain", "purin", "peach", "daisy", "koopa", "ice_climber", "sheik", "zelda", "mariod",
    "pichu", "falco", "marth", "lucina", "younglink", "ganon", "mewtwo", "roy", "chrom", "gamewatch",
    "metaknight", "pit", "pitb", "szerosuit", "wario", "snake", "ike", "ptrainer", "diddy", "lucas",
    "sonic", "dedede", "pikmin", "lucario", "robot", "toonlink", "wolf", "murabito", "rockman", "wiifit",
    "rosetta", "littlemac", "gekkouga", "palutena", "pacman", "reflet", "shulk", "koopajr", "duckhunt", "ryu",
    "ken", "cloud", "kamui", "bayonetta", "richter", "inkling", "ridley", "krool", "simon", "shizue",
    "gaogaen", "miifighter", "miiswordsman", "miigunner", "packun", "jack", "brave", "buddy", "dolly", "master",
    "tantan", "pickel", "edge", "element", "demon", "trail"};
/* (a fighter's other parts, as ui_chara_db names them: the Ice Climbers, the Pokemon Trainer's three, Pyra and Mythra.
 * flame_first / light_first - no "e" - are the ids a match's records really hold for Pyra / Mythra: the players' logs,
 * the handshake's ui_chara c1007314 3829f67e / c1007414 c6fc852a; with the eflame_* names alone no Pyra / Mythra match had
 * a key, its mastery report a fighter "" the lobby refused - the other player's points with it) */
static const struct { const char *key; int kind; } PARTS[] = {
    {"popo", 16}, {"nana", 16}, {"pzenigame", 37}, {"pfushigisou", 37}, {"plizardon", 37}, {"ptrainer_low", 37},
    {"eflame", 83}, {"elight", 83}, {"eflame_first", 83}, {"eflame_only", 83}, {"elight_first", 83}, {"elight_only", 83},
    {"flame_first", 83}, {"light_first", 83}};
#define NKEYS ((int)(sizeof KEYS / sizeof *KEYS))
#define NPARTS ((int)(sizeof PARTS / sizeof *PARTS))

const char *discord_fighter_key(int kind) { return kind >= 0 && kind < NKEYS ? KEYS[kind] : NULL; }
const char *discord_fighter_key_at(int i) {
    if (i >= 0 && i < NKEYS) return KEYS[i];
    return i >= NKEYS && i < NKEYS + NPARTS ? PARTS[i - NKEYS].key : NULL;
}
int discord_fighter_of_key(const char *key) {
    if (!key) return -1;
    for (int i = 0; i < NKEYS; i++) if (!strcmp(KEYS[i], key)) return i;
    for (int i = 0; i < NPARTS; i++) if (!strcmp(PARTS[i].key, key)) return PARTS[i].kind;
    return -1;
}

/* ---- SHA-256 and HMAC (FIPS 180-4, RFC 2104) ------------------------------------------------ */
static const uint32_t K256[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
    0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
    0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
    0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
#define ROR(x, n) ((x) >> (n) | (x) << (32 - (n)))
typedef struct { uint32_t h[8]; uint64_t len; uint8_t buf[64]; size_t used; } Sha;
static void sha_block(Sha *s, const uint8_t *b) {
    uint32_t w[64], a[8];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)b[i * 4] << 24 | (uint32_t)b[i * 4 + 1] << 16 | (uint32_t)b[i * 4 + 2] << 8 | b[i * 4 + 3];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ w[i - 15] >> 3, s1 = ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ w[i - 2] >> 10;
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    memcpy(a, s->h, sizeof a);
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = a[7] + (ROR(a[4], 6) ^ ROR(a[4], 11) ^ ROR(a[4], 25)) + ((a[4] & a[5]) ^ (~a[4] & a[6])) + K256[i] + w[i];
        uint32_t t2 = (ROR(a[0], 2) ^ ROR(a[0], 13) ^ ROR(a[0], 22)) + ((a[0] & a[1]) ^ (a[0] & a[2]) ^ (a[1] & a[2]));
        memmove(a + 1, a, 7 * sizeof *a);
        a[4] += t1;
        a[0] = t1 + t2;
    }
    for (int i = 0; i < 8; i++) s->h[i] += a[i];
}
static void sha_init(Sha *s) {
    static const uint32_t H0[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    memcpy(s->h, H0, sizeof H0);
    s->len = 0;
    s->used = 0;
}
static void sha_add(Sha *s, const void *data, size_t n) {
    const uint8_t *p = data;
    s->len += n;
    while (n) {
        size_t k = 64 - s->used < n ? 64 - s->used : n;
        memcpy(s->buf + s->used, p, k);
        s->used += k; p += k; n -= k;
        if (s->used == 64) { sha_block(s, s->buf); s->used = 0; }
    }
}
static void sha_end(Sha *s, uint8_t out[32]) {
    uint64_t bits = s->len * 8;
    uint8_t pad = 0x80, zero = 0, len[8];
    sha_add(s, &pad, 1);
    while (s->used != 56) sha_add(s, &zero, 1);
    for (int i = 0; i < 8; i++) len[i] = (uint8_t)(bits >> (56 - 8 * i));
    sha_add(s, len, 8);
    for (int i = 0; i < 8; i++) { out[i * 4] = (uint8_t)(s->h[i] >> 24); out[i * 4 + 1] = (uint8_t)(s->h[i] >> 16); out[i * 4 + 2] = (uint8_t)(s->h[i] >> 8); out[i * 4 + 3] = (uint8_t)s->h[i]; }
}
void discord_sha256(const void *data, size_t n, uint8_t out[32]) {
    Sha s;
    sha_init(&s);
    sha_add(&s, data, n);
    sha_end(&s, out);
}
void discord_hmac_sha256(const void *key, size_t kn, const void *msg, size_t mn, uint8_t out[32]) {
    uint8_t k[64] = {0}, pad[64], inner[32];
    if (kn > 64) discord_sha256(key, kn, k); else memcpy(k, key, kn);
    Sha s;
    for (int i = 0; i < 64; i++) pad[i] = k[i] ^ 0x36;
    sha_init(&s); sha_add(&s, pad, 64); sha_add(&s, msg, mn); sha_end(&s, inner);
    for (int i = 0; i < 64; i++) pad[i] = k[i] ^ 0x5c;
    sha_init(&s); sha_add(&s, pad, 64); sha_add(&s, inner, 32); sha_end(&s, out);
}
static void hex(const uint8_t *b, size_t n, char *out) {
    static const char d[] = "0123456789abcdef";
    for (size_t i = 0; i < n; i++) { out[i * 2] = d[b[i] >> 4]; out[i * 2 + 1] = d[b[i] & 15]; }
    out[n * 2] = 0;
}
static void hash16(const char *prefix, const char *v, char out[17]) {
    Sha s;
    uint8_t h[32];
    sha_init(&s);
    sha_add(&s, prefix, strlen(prefix));
    sha_add(&s, v, strlen(v));
    sha_end(&s, h);
    hex(h, 8, out);
}
void discord_player_id(const char *nsa_hex, char out[17]) { hash16("opensmash-player\n", nsa_hex, out); }
void discord_sign(const char *nsa_hex, const char *what, const char *player, int64_t t, const char *payload, char out[65]) {
    char msg[4096];   /* (a match report's data with its mastery object: some 1,200 characters at most) */
    int n = snprintf(msg, sizeof msg, "opensmash1\n%s\n%s\n%lld\n%s", what, player, (long long)t, payload ? payload : "");
    if (n < 0 || (size_t)n >= sizeof msg) { out[0] = 0; return; }
    uint8_t mac[32];
    discord_hmac_sha256(nsa_hex, strlen(nsa_hex), msg, (size_t)n, mac);
    hex(mac, 32, out);
}

/* ---- reading the pages' JSON: a small reader that walks values and skips what it does not want ---------------- */
static const char *ws(const char *p) { while (p && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++; return p; }
/* past a string (p at its opening quote), its text into out (escapes but \" and \\ kept as written); NULL: cut short */
static const char *str(const char *p, char *out, size_t cap) {
    size_t o = 0;
    for (p++; *p && *p != '"'; p++) {
        if (*p == '\\') { if (!p[1]) return NULL; p++; }
        if (out && o + 1 < cap) out[o++] = *p;
    }
    if (out && cap) out[o] = 0;
    return *p ? p + 1 : NULL;
}
static const char *skip(const char *p, int depth) {   /* past one value; NULL: cut short or too deep */
    p = ws(p);
    if (!p || !*p || depth > 32) return NULL;
    if (*p == '"') return str(p, NULL, 0);
    if (*p == '{' || *p == '[') {
        char close = *p == '{' ? '}' : ']';
        p = ws(p + 1);
        if (p && *p == close) return p + 1;
        for (;;) {
            if (close == '}') {
                if (!p || *p != '"' || !(p = str(p, NULL, 0)) || *(p = ws(p)) != ':') return NULL;
                p++;
            }
            if (!(p = skip(p, depth + 1))) return NULL;
            p = ws(p);
            if (*p == ',') { p = ws(p + 1); continue; }
            return *p == close ? p + 1 : NULL;
        }
    }
    if (*p == '-' || (*p >= '0' && *p <= '9')) { while (*p == '-' || *p == '+' || *p == '.' || *p == 'e' || *p == 'E' || (*p >= '0' && *p <= '9')) p++; return p; }
    if (!strncmp(p, "true", 4)) return p + 4;
    if (!strncmp(p, "false", 5)) return p + 5;
    if (!strncmp(p, "null", 4)) return p + 4;
    return NULL;
}
/* Each member of an object (p at '{'): fn(key, value start, ctx); returns past the object, NULL when malformed. */
typedef void (*MemberFn)(const char *key, const char *value, void *ctx);
static const char *members(const char *p, MemberFn fn, void *ctx) {
    p = ws(p);
    if (!p || *p != '{') return NULL;
    p = ws(p + 1);
    if (*p == '}') return p + 1;
    for (;;) {
        char key[32];
        if (*p != '"' || !(p = str(p, key, sizeof key)) || *(p = ws(p)) != ':') return NULL;
        const char *v = ws(p + 1);
        fn(key, v, ctx);
        if (!(p = skip(v, 1))) return NULL;
        p = ws(p);
        if (*p == ',') { p = ws(p + 1); continue; }
        return *p == '}' ? p + 1 : NULL;
    }
}
/* ---- the lobby ticket ----------------------------------------------------------------------------------------- */
int discord_lobby_ticket(char *out, size_t cap) {
    const char *t = getenv("SSBU_ONLINE_TICKET"), *f = getenv("SSBU_ONLINE_TICKET_FILE");
    size_t n = 0;
    if (!cap) return 0;
    out[0] = 0;
    if (t && *t) snprintf(out, cap, "%s", t);
    else if (f && *f) {
        FILE *fp = fopen(f, "rb");
        if (!fp) return 0;
        n = fread(out, 1, cap - 1, fp);
        fclose(fp);
        out[n] = 0;
    }
    n = strlen(out);
    while (n && (out[n - 1] == '\n' || out[n - 1] == '\r' || out[n - 1] == ' ')) out[--n] = 0;
    for (size_t i = 0; i < n; i++)
        if ((unsigned char)out[i] < 0x20 || (unsigned char)out[i] > 0x7e) { out[0] = 0; return 0; }   /* (a space may be in the name) */
    return n > 0;
}

/* ---- OpenSmash mastery points: GET /mastery/me ------------------------------------------------------------------ */
static int key_ok(const char *k) {   /* (a ui_chara_db name: lower-case letters, digits, '_') */
    if (!*k) return 0;
    for (; *k; k++) if (!((*k >= 'a' && *k <= 'z') || (*k >= '0' && *k <= '9') || *k == '_')) return 0;
    return 1;
}
typedef struct { char key[24]; long long points, veteran; int have_key; } MRow;
static long long number64(const char *v) { return (*v == '-' || (*v >= '0' && *v <= '9')) ? strtoll(v, NULL, 10) : 0; }
static void mrow_member(const char *key, const char *v, void *ctx) {
    MRow *r = ctx;
    if (!strcmp(key, "fighter") && *v == '"') {
        char k[64];
        if (str(v, k, sizeof k) && strlen(k) < sizeof r->key) { snprintf(r->key, sizeof r->key, "%s", k); r->have_key = 1; }
    } else if (!strcmp(key, "points")) r->points = number64(v);
    else if (!strcmp(key, "veteran")) r->veteran = number64(v);
}
typedef struct { DiscordMastery *m; int ok; } MAdd;
static void mastery_member(const char *key, const char *v, void *ctx) {
    MAdd *a = ctx;
    if (strcmp(key, "fighters") || *v != '[') return;
    const char *p = ws(v + 1);
    if (*p == ']') { a->ok = 1; return; }
    while (p && *p == '{') {
        MRow r = {"", 0, 0, 0};
        if (!(p = members(p, mrow_member, &r))) return;
        if (r.have_key && key_ok(r.key)) {
            if (r.points < 0) r.points = 0;
            if (r.points > 1000000000ll) r.points = 1000000000ll;
            if (r.veteran < 0) r.veteran = 0;
            if (r.veteran > 1000000) r.veteran = 1000000;
            DiscordMastery *m = a->m;
            int i = 0;
            while (i < m->n && strcmp(m->f[i].key, r.key)) i++;
            if (i == m->n && m->n < DISCORD_MASTERY_MAX) { memset(&m->f[i], 0, sizeof m->f[i]); snprintf(m->f[i].key, sizeof m->f[i].key, "%s", r.key); m->n++; }
            if (i < m->n) {
                m->f[i].points += r.points;   /* (each region counts its own matches: summed) */
                if (r.veteran > m->f[i].veteran) m->f[i].veteran = (int)r.veteran;   /* (one bonus, on every region: the largest) */
            }
        }
        p = ws(p);
        if (*p == ']') { a->ok = 1; return; }
        if (*p != ',') return;
        p = ws(p + 1);
    }
}
int discord_mastery_add(const char *json, DiscordMastery *m) {
    if (!json || !m) return 0;
    static DiscordMastery was;   /* (the caller's thread alone: the web thread, or a test) */
    was = *m;
    MAdd a = {m, 0};
    if (!members(json, mastery_member, &a) || !a.ok) { *m = was; return 0; }   /* (malformed, or no "fighters": nothing of it) */
    m->answers++;
    return 1;
}
int discord_mastery_of(const DiscordMastery *m, int kind, long long *out) {
    *out = 0;
    if (!m || !m->answers) return 0;
    for (int i = 0; kind >= 0 && i < m->n; i++)
        if (discord_fighter_of_key(m->f[i].key) == kind) *out += m->f[i].points + m->f[i].veteran;
    return 1;
}
