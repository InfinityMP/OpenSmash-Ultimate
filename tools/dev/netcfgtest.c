/* Offline checks of where the game goes online (runtime/net_relay.c's configure): the lobby from
 * SSBU_NET_RELAY, or from online_server.txt when started with --online as Play SSBU.bat does,
 * and net_relay_address(), which the game's Online mode (hle_online.c) logs in through. Nothing
 * is sent: only the settings are read. Each case runs in a child process of its own (the settings
 * are read once a process), in a folder of its own.
 *
 *   python -c "import sys; sys.path.insert(0,'tools'); import cc, subprocess; subprocess.run([cc.CLANG, '/nologo', '/O1', *cc.CFLAGS, 'tools/dev/netcfgtest.c', '/Febuild/netcfgtest.exe'], check=True)"
 *   build\netcfgtest.exe
 *
 * (tests/test_settings.py builds and runs it.) Exit code 0 when every check passes. */
#include "../../runtime/net_relay.c"
#include "../../runtime/net_region.c"
#include "../../runtime/hle_settings.c"
#include "../../runtime/hle_config.c"

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

/* (what net_relay.c reaches outside itself; never called here) */
const char *rt_data_dir = ".";
int rt_code_patches_on(void) { const char *e = getenv("SSBU_CODE_PATCHES"); return e && *e == '1'; }   /* (hle_mod_switch.c: SSBU_CODE_PATCHES here) */
const RtModule rt_module_main;
void vsock_deliver(u32 src_ip, u16 src_port, u32 dst_ip, u16 dst_port, const void *data, u32 len) {}
int ldn_in_network(u32 ip) { return 0; }
void ldn_listing(u32 seq, u32 owner, const u8 *info) {}
void ldn_list_end(u32 seq) {}
int pad_ini_convert(const char *from, const char *to) { return 0; }   /* (hle_config.c's, for an ssbu-recomp install: none here) */
const char *display_default_ini(void) { return ""; }

static int failures, checks;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

typedef struct Case {
    const char *name, *server_file, *env, *args;   /* server_file NULL: none; env: NAME=value or NULL */
    const char *address, *room;                     /* what net_relay_address() and the room are; address NULL: none */
    /* direct paths (net_relay.c direct_ok): never with a lobby server unless SSBU_NET_DIRECT=1; in a private room
     * (hosting, This network) on unless the Direct connections setting, online_direct.txt, says off */
    int direct;
    const char *direct_file, *told_file, *join;   /* (config/official_lobby.txt; config/discord_join.txt of an OpenSmash game) */
} Case;
#define TOLD "lobby.example:39421"
#define WITH "SSBU_OFFICIAL_LOBBY=" TOLD

static const Case CASES[] = {
    {"auto in the file: the lobby this game was told", "# the lobby\nauto\n", WITH, "--online", TOLD, "smash"},
    {"the lobby's own name with a code", TOLD " OurCode\n", WITH, "--online", TOLD, "OurCode"},
    {"auto with a code", "auto OurCode\n", WITH, "--online", TOLD, "OurCode"},
    {"no lobby was told: offline", "auto\n", NULL, "--online", NULL, "smash"},
    {"no lobby was told, SSBU_NET_RELAY=auto: offline", "off\n", "SSBU_NET_RELAY=auto", "--online", NULL, "smash"},
    {"the lobby in config/official_lobby.txt", "auto\n", NULL, "--online", TOLD, "smash", .told_file = "# ours\n" TOLD "\n"},
    /* ---- OpenSmash's servers: never, however they are named */
    {"OpenSmash's lobby in the file: the one told", "eu.lobby.opensmashultimate.com:39421 OurCode\n", WITH, "--online", TOLD, "OurCode"},
    {"OpenSmash's lobby in the file and none told: offline", "na.lobby.opensmashultimate.com:39421\n", NULL, "--online", NULL, "smash"},
    {"another of their names", "new.lobby.OpenSmashUltimate.com.:39421\n", NULL, "--online", NULL, "smash"},
    {"an older lobby of theirs", "smash.recomps.wtf:39421 OurCode\n", WITH, "--online", TOLD, "OurCode"},
    {"an older lobby of theirs and none told: offline", "opensmash-lobby.duckdns.org:39421\n", NULL, "--online", NULL, "smash"},
    {"their lobby as the one told: refused", "auto\n", "SSBU_OFFICIAL_LOBBY=eu.lobby.opensmashultimate.com:39421", "--online", NULL, "smash"},
    {"their lobby in config/official_lobby.txt: refused", "auto\n", NULL, "--online", NULL, "smash", .told_file = "smash.recomps.wtf:39421\n"},
    {"their lobby in SSBU_NET_RELAY: refused", "auto\n", "SSBU_NET_RELAY=sa.lobby.opensmashultimate.com:39421", "--online", NULL, "smash"},
    {"their words, na, eu and eos: the one told", "eos OurCode\n", WITH, "--online", TOLD, "OurCode"},
    {"na and none told: offline", "na\n", NULL, "--online", NULL, "smash"},
    {"a join for Discord left by their game: not read", "auto\n", WITH, "--online", TOLD, "smash", .join = "r eu.lobby.opensmashultimate.com:39421 abc 10.13.0.7"},
    {"a name that only looks like theirs is a server like any", "notrecomps.wtf:39421\n", NULL, "--online", "notrecomps.wtf:39421", "smash"},
    /* ---- everything else */
    {"a server of the player's own is kept", "smash.example:39421 friends\n", NULL, "--online", "smash.example:39421", "friends"},
    {"offline in the file", "off\n", WITH, "--online", NULL, "smash"},
    {"no file", NULL, WITH, "--online", NULL, "smash"},
    {"no --online: the file is not read", "auto\n", WITH, "", NULL, "smash"},
    {"SSBU_NET_RELAY wins", "auto\n", "SSBU_NET_RELAY=127.0.0.1:39420", "--online", "127.0.0.1:39420", "smash"},
    {"SSBU_NET_RELAY=off wins", "auto\n", "SSBU_NET_RELAY=off", "--online", NULL, "smash"},
    {"hosting a private room: no lobby", "auto\n", "SSBU_NET_HOST=1", "--online", NULL, "smash", .direct = 1},
    {"lan in the file: a private room found on this network, no lobby", "lan\n", NULL, "--online", NULL, "smash", .direct = 1},
    {"hosting a private room, Direct connections off: through the host's game alone", "auto\n", "SSBU_NET_HOST=1", "--online", NULL, "smash", .direct = 0, .direct_file = "off\n"},
    {"lan, Direct connections off", "lan\n", NULL, "--online", NULL, "smash", .direct = 0, .direct_file = "off\n"},
    {"lan, Direct connections on", "lan\n", NULL, "--online", NULL, "smash", .direct = 1, .direct_file = "on\n"},
    {"the lobby, Direct connections on in the file: relay only all the same", "auto\n", WITH, "--online", TOLD, "smash", .direct = 0, .direct_file = "on\n"},
    {"a server of the player's own, Direct connections on in the file: not asked for by the file", "smash.example:39421 friends\n", NULL, "--online", "smash.example:39421", "friends", .direct = 0, .direct_file = "on\n"},
    {"lan and a room code in the file", "lan ourroom\n", NULL, "--online", NULL, "ourroom", .direct = 1},
    {"SSBU_NET_RELAY=lan", "auto\n", "SSBU_NET_RELAY=lan", "--online", NULL, "smash", .direct = 1},
    {"host in the file: a private room hosted by this game, no lobby", "host\n", NULL, "--online", NULL, "smash", .direct = 1},
    {"host and a room name in the file", "host ourroom\n", NULL, "--online", NULL, "ourroom", .direct = 1},
    {"host, Direct connections off", "host\n", NULL, "--online", NULL, "smash", .direct = 0, .direct_file = "off\n"},
    {"SSBU_NET_RELAY=host (the macOS / Linux launchers)", "host\n", "SSBU_NET_RELAY=host", "--online", NULL, "smash", .direct = 1},
};
/* The child: reads the settings as the game does and writes what it found to result.txt. */
static int child(int argc, char **argv) {
    settings_args(argc, argv);
    const char *a = net_relay_address();
    FILE *f = fopen("result.txt", "wb");
    if (!f) return 1;
    fprintf(f, "%s\n%s\n%d\n", a ? a : "(none)", room, direct_ok);
    fclose(f);
    return 0;
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--child")) return child(argc, argv);
    static const char *const VARS[] = {"SSBU_NET_RELAY", "SSBU_NET_HOST", "SSBU_NET_ROOM", "SSBU_NET_NAME", "SSBU_NET_DIRECT", "SSBU_OFFICIAL_LOBBY", "SSBU_EOS", "SSBU_EOS_FIRST"};   /* (SSBU_EOS*: gone in 0.5.0, cleared all the same) */
    for (int v = 0; v < (int)(sizeof VARS / sizeof *VARS); v++) SetEnvironmentVariableA(VARS[v], NULL);
    char exe[MAX_PATH], base[MAX_PATH];
    GetModuleFileNameA(NULL, exe, sizeof exe);
    GetTempPathA(sizeof base, base);
    for (int k = 0; k < (int)(sizeof CASES / sizeof *CASES); k++) {
        const Case *t = &CASES[k];
        char dir[MAX_PATH + 32], file[MAX_PATH + 64], cmd[2 * MAX_PATH], env[128] = "";
        snprintf(dir, sizeof dir, "%snetcfg%lu_%d", base, GetCurrentProcessId(), k);
        CreateDirectoryA(dir, NULL);
        if (t->server_file) {
            snprintf(file, sizeof file, "%s\\online_server.txt", dir);
            FILE *f = fopen(file, "wb");
            fputs(t->server_file, f);
            fclose(f);
        }
        static const char *const MORE_FILES[] = {"official_lobby.txt", "discord_join.txt"};
        const char *more_text[] = {t->told_file, t->join};
        snprintf(file, sizeof file, "%s\\config", dir);
        CreateDirectoryA(file, NULL);
        for (int r = 0; r < 2; r++)
            if (more_text[r]) {
                snprintf(file, sizeof file, "%s\\config\\%s", dir, MORE_FILES[r]);
                FILE *f = fopen(file, "wb");
                fputs(more_text[r], f);
                if (r == 1) fprintf(f, " %lld\n", (long long)time(NULL));
                fclose(f);
            }
        if (t->direct_file) {
            snprintf(file, sizeof file, "%s\\config\\online_direct.txt", dir);
            FILE *f = fopen(file, "wb");
            fputs(t->direct_file, f);
            fclose(f);
        }
        char *eq = NULL;
        if (t->env) { snprintf(env, sizeof env, "%s", t->env); eq = strchr(env, '='); *eq = 0; SetEnvironmentVariableA(env, eq + 1); }
        snprintf(cmd, sizeof cmd, "\"%s\" --child %s", exe, t->args);
        STARTUPINFOA si = {sizeof si};
        PROCESS_INFORMATION pi;
        DWORD code = 1;
        if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, dir, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 30000);
            GetExitCodeProcess(pi.hProcess, &code);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        }
        if (t->env) SetEnvironmentVariableA(env, NULL);
        char got_address[300] = "", got_room[64] = "", got_direct[16] = "";
        snprintf(file, sizeof file, "%s\\result.txt", dir);
        FILE *f = fopen(file, "rb");
        if (f) {
            if (fgets(got_address, sizeof got_address, f)) got_address[strcspn(got_address, "\r\n")] = 0;
            if (fgets(got_room, sizeof got_room, f)) got_room[strcspn(got_room, "\r\n")] = 0;
            if (fgets(got_direct, sizeof got_direct, f)) got_direct[strcspn(got_direct, "\r\n")] = 0;
            fclose(f);
        }
        CHECK(code == 0 && f, "%s: the child did not run (exit %lu)", t->name, code);
        const char *want = t->address ? t->address : "(none)";
        CHECK(!strcmp(got_address, want), "%s: the lobby address is '%s', wanted '%s'", t->name, got_address, want);
        CHECK(!strcmp(got_room, t->room), "%s: the lobby code is '%s', wanted '%s'", t->name, got_room, t->room);
        CHECK(atoi(got_direct) == t->direct, "%s: direct paths %s, wanted %d", t->name, got_direct, t->direct);
        for (int r = 0; r < 2; r++) {
            snprintf(file, sizeof file, "%s\\config\\%s", dir, MORE_FILES[r]);
            DeleteFileA(file);
        }
        snprintf(file, sizeof file, "%s\\result.txt", dir);
        DeleteFileA(file);
        snprintf(file, sizeof file, "%s\\online_server.txt", dir);
        DeleteFileA(file);
        snprintf(file, sizeof file, "%s\\config\\online_direct.txt", dir);
        DeleteFileA(file);
        snprintf(file, sizeof file, "%s\\config\\online_name.txt", dir);   /* (picked by the game when online) */
        DeleteFileA(file);
        snprintf(file, sizeof file, "%s\\config\\version.ini", dir);   /* (the settings folder, made at the first start) */
        DeleteFileA(file);
        snprintf(file, sizeof file, "%s\\config", dir);
        RemoveDirectoryA(file);
        RemoveDirectoryA(dir);
    }
    printf("%d checks, %d failed\n", checks, failures);
    return failures != 0;
}

/* (debug_perf_session.c, not linked here: the session summary's clean end, kernel.c svcExitProcess, gpu_menu.c Quit, hle_settings.c restart) */
void perf_session_clean_exit(void) {}
