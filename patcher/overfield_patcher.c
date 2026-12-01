/* Overfield Patcher (by RozenCrimsonvale): makes a COPY of a player's OverField that plays on a Rozefield server.
 *
 * The player picks their game folder (Steam or the OverField launcher), where the copy goes, and optionally a server
 * (invite code RZ-XXXX-XXX, name or address). The tool copies the game and changes only what the copy needs to
 * connect; the player's own game is never written to. Undo puts the copy back as it came.
 *
 * What the copy gets (each original kept next to it as <file>.orig):
 *   launcher_Data\Plugins\Win\PCSDK_release\PCSDKUI.exe   the Rozefield login window (server/sdk_stub)
 *   launcher_Data\Plugins\Win\PCSDK_release\rozefield_sdk.ini   [link] target, [server] address / ip
 *   rozefield_servers.json                                the default server in the login window's list
 *   winhttp.dll                                           the Rozefield link (server/link_relay)
 *   launcher_Data\StreamingAssets\Config.txt              UseCustomConfig = TRUE, RemoteServerIP = 127.0.0.1
 *   launcher_Data\il2cpp_data\Metadata\global-metadata.dat   the address lookup 8.134.240.36 -> 127.0.0.1
 *   launcher_Data\data.unity3d                            the built-in dispatch address -> http://127.0.0.1:18881
 *   launcher_Data\app.info                                Inutan/OverField -> Rozefield/Rozefield (own settings)
 * No game code changes, no QOL files, no plugins.
 *
 * Build (any OS with Python): pip install ziglang
 *   python -m ziglang cc -target x86_64-windows-gnu -O2 -s -municode -Wl,--subsystem,windows
 *       overfield_patcher.c unity_dispatch.c patcher.rc -o "Overfield Patcher.exe"
 *       -lcomctl32 -lshell32 -lole32 -lws2_32 -ladvapi32 -luser32 -lgdi32
 * (patcher/build.sh does exactly this.)
 */
#define WIN32_LEAN_AND_MEAN
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <ctype.h>
#include <stdint.h>
#include <stdarg.h>
#include "unity_dispatch.h"

#define APPNAME L"Overfield Patcher"
#define GAME_VERSION "2026-10-24-12-00-58"   /* the client build Rozefield servers speak (server --client-version) */
#define LOOKUP_OFFICIAL "8.134.240.36"
#define RES_LOGIN 101
#define RES_LINK 102

#define SDK L"\\launcher_Data\\Plugins\\Win\\PCSDK_release"
#define F_LOGIN SDK L"\\PCSDKUI.exe"
#define F_SDKINI SDK L"\\rozefield_sdk.ini"
#define F_CONFIG L"\\launcher_Data\\StreamingAssets\\Config.txt"
#define F_META L"\\launcher_Data\\il2cpp_data\\Metadata\\global-metadata.dat"
#define F_DATA L"\\launcher_Data\\data.unity3d"
#define F_APPINFO L"\\launcher_Data\\app.info"
#define F_LINK L"\\winhttp.dll"
#define F_SERVERS L"\\rozefield_servers.json"
#define F_MARK L"\\rozefield_patcher.ini"
/* every file that is changed in place (and kept as .orig) */
static const wchar_t *CHANGED[] = {F_LOGIN, F_CONFIG, F_META, F_DATA, F_APPINFO, F_LINK};
#define NCHANGED (int)(sizeof CHANGED / sizeof CHANGED[0])

enum { ID_GAME = 100, ID_GAMEB, ID_STEAM, ID_LAUNCHER, ID_DEST, ID_DESTB, ID_SRV, ID_CHECK, ID_GO, ID_UNDO, ID_OPEN, ID_PLAY, ID_LOG,
       ID_PROG, ID_GINFO, ID_DINFO, ID_SINFO };
#define WM_LOG (WM_APP + 1)
#define WM_PROG (WM_APP + 2)
#define WM_DONE (WM_APP + 3)
#define WM_SRVINFO (WM_APP + 4)

static HWND g_win, g_eGame, g_eDest, g_eSrv, g_log, g_prog, g_gInfo, g_dInfo, g_sInfo, g_bGo, g_bUndo, g_bPlay, g_bOpen;
static HFONT g_font, g_fontB, g_fontT;
static int g_dpi = 96;
static wchar_t g_exedir[MAX_PATH], g_ini[MAX_PATH];
static volatile LONG g_busy, g_cancel;
static volatile LONGLONG g_done, g_total, g_filebase;
static int S(int v) { return MulDiv(v, g_dpi, 96); }

/* ---------------------------------------------------------------- small helpers */
static FILE *g_cli;   /* command-line mode: the log goes here */
static void post_log(const wchar_t *fmt, ...) {
    wchar_t *b = (wchar_t *)malloc(2048 * sizeof(wchar_t)); va_list a; va_start(a, fmt); vswprintf(b, 2048, fmt, a); va_end(a);
    if (g_cli) { char u[4096]; WideCharToMultiByte(CP_UTF8, 0, b, -1, u, sizeof u, NULL, NULL); fprintf(g_cli, "%s\n", u); fflush(g_cli); free(b); return; }
    PostMessageW(g_win, WM_LOG, 0, (LPARAM)b);
}
static void log_now(const wchar_t *s) {   /* UI thread */
    int n = GetWindowTextLengthW(g_log); SendMessageW(g_log, EM_SETSEL, n, n);
    SYSTEMTIME t; GetLocalTime(&t); wchar_t ts[16]; swprintf(ts, 16, L"%02d:%02d  ", t.wHour, t.wMinute);
    SendMessageW(g_log, EM_REPLACESEL, FALSE, (LPARAM)ts); SendMessageW(g_log, EM_REPLACESEL, FALSE, (LPARAM)s);
    SendMessageW(g_log, EM_REPLACESEL, FALSE, (LPARAM)L"\r\n");
}
static int exists(const wchar_t *p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static int is_dir(const wchar_t *p) { DWORD a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
static void cat(wchar_t *out, const wchar_t *dir, const wchar_t *rel) { swprintf(out, MAX_PATH * 2, L"%ls%ls", dir, rel); }
static void trim_slash(wchar_t *p) { size_t l = wcslen(p); while (l > 3 && (p[l - 1] == L'\\' || p[l - 1] == L'/')) p[--l] = 0; }
static void full_path(wchar_t *p) { wchar_t t[MAX_PATH * 2]; if (GetFullPathNameW(p, MAX_PATH * 2, t, NULL)) wcscpy(p, t); trim_slash(p); }
static int has_game(const wchar_t *dir) {
    wchar_t a[MAX_PATH * 2], b[MAX_PATH * 2]; cat(a, dir, L"\\launcher.exe"); cat(b, dir, L"\\launcher_Data");
    return exists(a) && is_dir(b);
}
static int inside(const wchar_t *a, const wchar_t *b) {   /* a is b or inside b */
    size_t n = wcslen(b); return !_wcsnicmp(a, b, n) && (a[n] == 0 || a[n] == L'\\');
}
static char *slurp(const wchar_t *p, DWORD *n) {
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); if (h == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER sz; GetFileSizeEx(h, &sz); if (sz.QuadPart > 0x7fffffff) { CloseHandle(h); return NULL; }
    char *b = (char *)malloc((size_t)sz.QuadPart + 1); DWORD got = 0;
    if (!b || !ReadFile(h, b, (DWORD)sz.QuadPart, &got, NULL) || got != (DWORD)sz.QuadPart) { CloseHandle(h); free(b); return NULL; }
    CloseHandle(h); b[got] = 0; if (n) *n = got; return b;
}
static int spill(const wchar_t *p, const void *d, DWORD n) {
    HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD w = 0; int ok = WriteFile(h, d, n, &w, NULL) && w == n; if (!CloseHandle(h)) ok = 0; return ok;
}
static int is_global(const wchar_t *dir) {   /* the Global build logs in through PCSDK_release; the China (bilibili) build has none */
    wchar_t f[MAX_PATH * 2]; cat(f, dir, F_LOGIN); return exists(f);
}
static void game_version(const wchar_t *dir, char *out, int n) {
    wchar_t p[MAX_PATH * 2]; cat(p, dir, L"\\version"); char *v = slurp(p, NULL); out[0] = 0;
    if (!v) return; int i = 0; while (v[i] && v[i] != '\r' && v[i] != '\n' && v[i] != ' ' && i < n - 1) { out[i] = v[i]; i++; } out[i] = 0; free(v);
}
static void fmt_gb(wchar_t *out, LONGLONG b) { swprintf(out, 32, L"%.1f GB", b / 1073741824.0); }

/* ---------------------------------------------------------------- finding the game */
static int find_steam(wchar_t *out) {
    wchar_t steam[MAX_PATH]; DWORD n = sizeof steam; out[0] = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, NULL, steam, &n) != ERROR_SUCCESS) {
        n = sizeof steam;
        if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath", RRF_RT_REG_SZ, NULL, steam, &n) != ERROR_SUCCESS) return 0;
    }
    for (wchar_t *c = steam; *c; c++) if (*c == L'/') *c = L'\\';
    wchar_t libs[16][MAX_PATH]; int nl = 0; wcscpy(libs[nl++], steam);
    wchar_t vdf[MAX_PATH * 2]; swprintf(vdf, MAX_PATH * 2, L"%ls\\steamapps\\libraryfolders.vdf", steam);
    char *t = slurp(vdf, NULL);
    for (char *q = t; q && (q = strstr(q, "\"path\"")) && nl < 16; q += 6) {   /* "path"   "H:\\SteamLibrary" */
        char *a = strchr(q + 6, '"'); if (!a) break; char *b = a + 1, v[MAX_PATH]; int i = 0;
        while (*b && *b != '"' && i < MAX_PATH - 1) { if (*b == '\\' && b[1] == '\\') b++; v[i++] = *b++; } v[i] = 0;
        MultiByteToWideChar(CP_UTF8, 0, v, -1, libs[nl++], MAX_PATH);
    }
    free(t);
    for (int i = 0; i < nl; i++) {
        swprintf(out, MAX_PATH, L"%ls\\steamapps\\common\\OverField", libs[i]); trim_slash(out);
        if (has_game(out)) return 1;
    }
    out[0] = 0; return 0;
}
static int find_launcher_game(wchar_t *out) {   /* the OverField launcher installs into <dir>\OverField Game */
    out[0] = 0;
    const wchar_t *roots[] = {L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall", L"Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall"};
    HKEY hives[] = {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER};
    for (int h = 0; h < 2 && !out[0]; h++) for (int r = 0; r < 2 && !out[0]; r++) {
        HKEY k; if (RegOpenKeyExW(hives[h], roots[r], 0, KEY_READ, &k)) continue;
        wchar_t sub[256];
        for (DWORD i = 0; !out[0]; i++) {
            DWORD sl = 256; if (RegEnumKeyExW(k, i, sub, &sl, NULL, NULL, NULL, NULL)) break;
            wchar_t name[256] = L"", loc[MAX_PATH] = L""; DWORD n1 = sizeof name, n2 = sizeof loc;
            RegGetValueW(k, sub, L"DisplayName", RRF_RT_REG_SZ, NULL, name, &n1);
            if (!wcsstr(name, L"OverField") || wcsstr(name, L"Steam")) continue;
            if (RegGetValueW(k, sub, L"InstallLocation", RRF_RT_REG_SZ, NULL, loc, &n2) == ERROR_SUCCESS && loc[0]) {
                wchar_t *l = loc; if (*l == L'"') l++; size_t ln = wcslen(l); if (ln && l[ln - 1] == L'"') l[--ln] = 0; trim_slash(l);
                swprintf(out, MAX_PATH, L"%ls\\OverField Game", l);
                if (!has_game(out)) out[0] = 0;
            }
        }
        RegCloseKey(k);
    }
    return out[0] != 0;
}
/* is a game from this folder running? */
static int game_running(const wchar_t *dir) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W e; e.dwSize = sizeof e; int hit = 0;
    if (s == INVALID_HANDLE_VALUE) return 0;
    if (Process32FirstW(s, &e)) do {
        if (_wcsicmp(e.szExeFile, L"launcher.exe") && _wcsicmp(e.szExeFile, L"PCSDKUI.exe")) continue;
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID); if (!p) continue;
        wchar_t img[MAX_PATH * 2]; DWORD n = MAX_PATH * 2;
        if (QueryFullProcessImageNameW(p, 0, img, &n) && inside(img, dir)) hit = 1;
        CloseHandle(p);
    } while (!hit && Process32NextW(s, &e));
    CloseHandle(s); return hit;
}

/* ---------------------------------------------------------------- the server the player typed */
static const char B32[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
static int read_code(const char *s, char *ip) {   /* RZ-XXXX-XXX: an IPv4 address in base32 (same as the login window) */
    if (toupper((unsigned char)s[0]) != 'R' || toupper((unsigned char)s[1]) != 'Z') return 0;
    unsigned long long v = 0; int n = 0;
    for (const char *p = s + 2; *p; p++) {
        if (*p == '-' || *p == ' ') continue;
        char ch = (char)toupper((unsigned char)*p); if (ch == 'O') ch = '0'; if (ch == 'I' || ch == 'L') ch = '1';
        const char *q = strchr(B32, ch); if (!q || !*q) return 0; v = (v << 5) | (unsigned)(q - B32); n++;
    }
    if (n != 7 || v > 0xFFFFFFFFull) return 0;
    sprintf(ip, "%u.%u.%u.%u", (unsigned)(v >> 24) & 255, (unsigned)(v >> 16) & 255, (unsigned)(v >> 8) & 255, (unsigned)v & 255); return 1;
}
/* typed text -> address as typed (cleaned), and the link target: host[:port] with an invite code turned into its address */
static int clean_server(const wchar_t *w, char *addr, char *target, char *host, int *port) {
    char a[300]; WideCharToMultiByte(CP_UTF8, 0, w, -1, a, sizeof a, NULL, NULL);
    char *b = a; while (*b == ' ' || *b == '\t') b++;
    char *e = b + strlen(b); while (e > b && (e[-1] == ' ' || e[-1] == '/' || e[-1] == '\t')) *--e = 0;
    if (!_strnicmp(b, "http://", 7)) b += 7;
    for (char *c = b; *c; c++) if ((unsigned char)*c < 33 || (unsigned char)*c > 126) return -1;   /* names and addresses only */
    snprintf(addr, 256, "%s", b);
    if (!*b) { target[0] = host[0] = 0; *port = 0; return 0; }
    char h[256]; snprintf(h, sizeof h, "%s", b); char *col = strrchr(h, ':'); *port = 0;
    if (col) { *col = 0; *port = atoi(col + 1); if (*port <= 0 || *port > 65535) return -1; }
    char ip[64]; if (read_code(h, ip)) snprintf(h, sizeof h, "%s", ip);
    snprintf(host, 256, "%s", h);
    if (*port) snprintf(target, 256, "%s:%d", h, *port); else snprintf(target, 256, "%s", h);
    return 1;
}
static SOCKET dial(const char *host, int port, int ms) {
    char ps[16]; snprintf(ps, sizeof ps, "%d", port);
    struct addrinfo hn = {0}, *r = NULL; hn.ai_family = AF_INET; hn.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, ps, &hn, &r) || !r) return INVALID_SOCKET;
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0); u_long nb = 1; ioctlsocket(s, FIONBIO, &nb);
    connect(s, r->ai_addr, (int)r->ai_addrlen); freeaddrinfo(r);
    fd_set wr, ex; FD_ZERO(&wr); FD_ZERO(&ex); FD_SET(s, &wr); FD_SET(s, &ex); struct timeval tv = {ms / 1000, (ms % 1000) * 1000};
    if (select(0, NULL, &wr, &ex, &tv) != 1 || FD_ISSET(s, &ex)) { closesocket(s); return INVALID_SOCKET; }
    nb = 0; ioctlsocket(s, FIONBIO, &nb); DWORD to = 5000; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&to, sizeof to);
    return s;
}
static void json_str(const char *js, const char *key, char *out, int n) {
    char k[64]; snprintf(k, sizeof k, "\"%s\"", key); out[0] = 0; const char *p = strstr(js, k); if (!p) return;
    p = strchr(p + strlen(k), ':'); if (!p) return; p++; while (*p == ' ') p++;
    if (*p == '"') { p++; int i = 0; while (*p && *p != '"' && i < n - 1) out[i++] = *p++; out[i] = 0; }
    else { int i = 0; while (*p && *p != ',' && *p != '}' && i < n - 1) out[i++] = *p++; out[i] = 0; }
}
/* ask the server who it is (its link port 18880, else 18881): 1 = answered, 0 = no answer, -1 = name not found */
static int probe_server(const char *host, int port, char *name, char *version, char *online) {
    name[0] = version[0] = online[0] = 0;
    struct addrinfo hn = {0}, *r = NULL; hn.ai_family = AF_INET;
    if (getaddrinfo(host, NULL, &hn, &r) || !r) return -1;
    freeaddrinfo(r);
    int ports[2] = {port ? port : 18880, port ? 0 : 18881};
    for (int i = 0; i < 2 && ports[i]; i++) {
        SOCKET s = dial(host, ports[i], 4000); if (s == INVALID_SOCKET) continue;
        const char *rq = "GET /rozefield/info HTTP/1.0\r\nHost: rozefield\r\n\r\n"; send(s, rq, (int)strlen(rq), 0);
        char buf[8192]; int got = 0, k;
        while (got < (int)sizeof buf - 1 && (k = recv(s, buf + got, sizeof buf - 1 - got, 0)) > 0) got += k;
        buf[got] = 0; closesocket(s);
        char *body = strstr(buf, "\r\n\r\n");
        if (body && strstr(body, "rozefield-info")) {
            json_str(body, "name", name, 96); json_str(body, "version", version, 96); json_str(body, "online", online, 16); return 1;
        }
    }
    return 0;
}

/* ---------------------------------------------------------------- copying */
static LONGLONG tree_size(const wchar_t *dir, int *files) {
    wchar_t pat[MAX_PATH * 2]; cat(pat, dir, L"\\*"); WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd); LONGLONG t = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        wchar_t p[MAX_PATH * 2]; swprintf(p, MAX_PATH * 2, L"%ls\\%ls", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) t += tree_size(p, files);
        else { t += ((LONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow; if (files) (*files)++; }
    } while (FindNextFileW(h, &fd));
    FindClose(h); return t;
}
static DWORD CALLBACK copy_progress(LARGE_INTEGER total, LARGE_INTEGER done, LARGE_INTEGER a, LARGE_INTEGER b, DWORD c, DWORD d, HANDLE e, HANDLE f, LPVOID ctx) {
    (void)total; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)ctx;
    g_done = g_filebase + done.QuadPart;
    static DWORD last; DWORD now = GetTickCount();
    if (now - last > 150 && g_total && !g_cli) { last = now; PostMessageW(g_win, WM_PROG, (WPARAM)(g_done * 1000 / g_total), 0); }
    return g_cancel ? PROGRESS_CANCEL : PROGRESS_CONTINUE;
}
static int tree_copy(const wchar_t *from, const wchar_t *to, wchar_t *bad) {
    if (!CreateDirectoryW(to, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) { wcscpy(bad, to); return 0; }
    wchar_t pat[MAX_PATH * 2]; cat(pat, from, L"\\*"); WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) { wcscpy(bad, from); return 0; }
    int ok = 1;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        wchar_t a[MAX_PATH * 2], b[MAX_PATH * 2]; swprintf(a, MAX_PATH * 2, L"%ls\\%ls", from, fd.cFileName); swprintf(b, MAX_PATH * 2, L"%ls\\%ls", to, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ok = tree_copy(a, b, bad);
        else {
            LONGLONG sz = ((LONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            SetFileAttributesW(b, FILE_ATTRIBUTE_NORMAL);   /* copying again over an older copy */
            if (!CopyFileExW(a, b, copy_progress, NULL, NULL, 0)) { wcscpy(bad, a); ok = 0; }
            g_filebase += sz; g_done = g_filebase;
            SetFileAttributesW(b, fd.dwFileAttributes & ~FILE_ATTRIBUTE_READONLY);
        }
    } while (ok && !g_cancel && FindNextFileW(h, &fd));
    FindClose(h); return ok && !g_cancel;
}

/* ---------------------------------------------------------------- the changes (always in the copy) */
/* the file as it came is kept as <f>.orig, once; the change is always made from the .orig, so it can be run again */
static int keep_orig(const wchar_t *f) {
    wchar_t o[MAX_PATH * 2]; swprintf(o, MAX_PATH * 2, L"%ls.orig", f);
    if (exists(o)) return 1;
    if (!exists(f)) return 1;
    return CopyFileW(f, o, TRUE);
}
static void orig_of(wchar_t *o, const wchar_t *f) { swprintf(o, MAX_PATH * 2, L"%ls.orig", f); }
/* a copy of a game that was already changed starts as the official files */
static int put_back(const wchar_t *dir) {
    int n = 0;
    for (int i = 0; i < NCHANGED; i++) {
        wchar_t f[MAX_PATH * 2], o[MAX_PATH * 2]; cat(f, dir, CHANGED[i]); orig_of(o, f);
        if (exists(o)) { SetFileAttributesW(f, FILE_ATTRIBUTE_NORMAL); if (CopyFileW(o, f, FALSE)) { SetFileAttributesW(o, FILE_ATTRIBUTE_NORMAL); DeleteFileW(o); n++; } }
    }
    const wchar_t *added[] = {F_SERVERS, F_MARK};
    for (int i = 0; i < 2; i++) { wchar_t f[MAX_PATH * 2]; cat(f, dir, added[i]); if (exists(f)) { DeleteFileW(f); n++; } }
    wchar_t f[MAX_PATH * 2], o[MAX_PATH * 2]; cat(f, dir, F_LINK); orig_of(o, f);
    if (exists(f) && !exists(o)) {   /* the official game has no winhttp.dll: remove it only if it is a Rozefield link */
        DWORD fn = 0; char *have = slurp(f, &fn); int ours = 0;
        for (DWORD i = 0; have && i + 9 <= fn && !ours; i++) if (!memcmp(have + i, "RZL1 gate", 9)) ours = 1;
        free(have);
        if (ours) { SetFileAttributesW(f, FILE_ATTRIBUTE_NORMAL); DeleteFileW(f); n++; }
    }
    return n;
}
static int write_res(int id, const wchar_t *f) {
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(id), (LPCWSTR)RT_RCDATA); if (!r) return 0;
    const void *d = LockResource(LoadResource(NULL, r)); DWORD n = SizeofResource(NULL, r);
    SetFileAttributesW(f, FILE_ATTRIBUTE_NORMAL);
    return d && spill(f, d, n);
}
static int patch_config(const wchar_t *dir) {   /* UseCustomConfig = TRUE, RemoteServerIP = 127.0.0.1 */
    wchar_t f[MAX_PATH * 2], o[MAX_PATH * 2]; cat(f, dir, F_CONFIG); orig_of(o, f);
    if (!keep_orig(f)) return 0;
    DWORD n; char *t = slurp(exists(o) ? o : f, &n); if (!t) return 0;
    char *out = (char *)calloc(n + 256, 1); int c = 0, r = 0;
    for (char *line = t; *line;) {
        char *nl = strchr(line, '\n'); size_t len = nl ? (size_t)(nl - line + 1) : strlen(line);
        char *k = line; while (*k == ' ' || *k == '\t') k++;
        if (!_strnicmp(k, "UseCustomConfig", 15)) { strcat(out, "UseCustomConfig = TRUE\r\n"); c = 1; }
        else if (!_strnicmp(k, "RemoteServerIP", 14)) { strcat(out, "RemoteServerIP = 127.0.0.1\r\n"); r = 1; }
        else { strncat(out, line, len); if (!nl) strcat(out, "\r\n"); }
        line += len;
    }
    if (!c) strcat(out, "UseCustomConfig = TRUE\r\n");
    if (!r) strcat(out, "RemoteServerIP = 127.0.0.1\r\n");
    int ok = spill(f, out, (DWORD)strlen(out)); free(out); free(t); return ok;
}
/* the address lookup: the string literal "8.134.240.36" in global-metadata.dat -> "127.0.0.1" (length in the literal table) */
static int patch_lookup(const wchar_t *dir, wchar_t *why) {
    wchar_t f[MAX_PATH * 2], o[MAX_PATH * 2]; cat(f, dir, F_META); orig_of(o, f);
    if (!keep_orig(f)) { wcscpy(why, L"can't keep the original"); return 0; }
    DWORD n; unsigned char *d = (unsigned char *)slurp(exists(o) ? o : f, &n);
    if (!d || n < 32) { free(d); wcscpy(why, L"can't read it"); return 0; }
    uint32_t lo, ls, ldo; memcpy(&lo, d + 8, 4); memcpy(&ls, d + 12, 4); memcpy(&ldo, d + 16, 4);
    const char *old = LOOKUP_OFFICIAL, *nw = "127.0.0.1"; size_t ol = strlen(old), nl = strlen(nw);
    int hit = -1; long at = -1;
    for (long i = ldo; i + (long)ol <= (long)n && hit < 0; i++) {
        if (memcmp(d + i, old, ol)) continue;
        int32_t pos = (int32_t)(i - ldo);
        for (uint32_t k = 0; k + 8 <= ls && lo + k + 8 <= n; k += 8) {
            uint32_t len; int32_t idx; memcpy(&len, d + lo + k, 4); memcpy(&idx, d + lo + k + 4, 4);
            if (idx == pos && len == ol) { hit = (int)(lo + k); at = i; break; }
        }
    }
    if (hit < 0) { free(d); wcscpy(why, L"the official lookup address isn't in this game build"); return 0; }
    memcpy(d + at, nw, nl); uint32_t L = (uint32_t)nl; memcpy(d + hit, &L, 4);
    SetFileAttributesW(f, FILE_ATTRIBUTE_NORMAL);
    int ok = spill(f, d, n); free(d); if (!ok) wcscpy(why, L"can't write it"); return ok;
}
static int patch_dispatch(const wchar_t *dir, wchar_t *why) {
    wchar_t f[MAX_PATH * 2], o[MAX_PATH * 2], t[MAX_PATH * 2]; cat(f, dir, F_DATA); orig_of(o, f); swprintf(t, MAX_PATH * 2, L"%ls.rztmp", f);
    if (!exists(o) && !MoveFileW(f, o)) { wcscpy(why, L"can't keep the original"); return 0; }   /* 90 MB: moved, not copied */
    char so[MAX_PATH * 4], st[MAX_PATH * 4], err[256];
    WideCharToMultiByte(CP_UTF8, 0, o, -1, so, sizeof so, NULL, NULL); WideCharToMultiByte(CP_UTF8, 0, t, -1, st, sizeof st, NULL, NULL);
    int r = rz_patch_dispatch(so, st, RZD_OFFICIAL, RZD_LINK, err, sizeof err);
    if (r == RZD_ALREADY) { CopyFileW(o, f, FALSE); return 1; }
    if (r != RZD_OK) { DeleteFileW(t); if (!exists(f)) CopyFileW(o, f, FALSE); swprintf(why, 300, L"%hs", err); return 0; }
    /* check the result before it replaces anything */
    char chk[MAX_PATH * 4]; snprintf(chk, sizeof chk, "%s.check", st);
    if (rz_patch_dispatch(st, chk, RZD_OFFICIAL, RZD_LINK, err, sizeof err) != RZD_ALREADY) {
        wchar_t wc[MAX_PATH * 2]; MultiByteToWideChar(CP_UTF8, 0, chk, -1, wc, MAX_PATH * 2); DeleteFileW(wc); DeleteFileW(t);
        if (!exists(f)) CopyFileW(o, f, FALSE);
        wcscpy(why, L"the changed file didn't check out"); return 0;
    }
    SetFileAttributesW(f, FILE_ATTRIBUTE_NORMAL);
    if (!MoveFileExW(t, f, MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(t); if (!exists(f)) CopyFileW(o, f, FALSE); wcscpy(why, L"can't replace it"); return 0; }
    return 1;
}
static int patch_appinfo(const wchar_t *dir) {   /* own name: own Windows settings, can run beside the official game */
    wchar_t f[MAX_PATH * 2]; cat(f, dir, F_APPINFO);
    if (!keep_orig(f)) return 0;
    SetFileAttributesW(f, FILE_ATTRIBUTE_NORMAL);
    return spill(f, "Rozefield\nRozefield", 19);
}
/* the copy keeps its window settings under its own name: start it with the official game's window settings */
static int copy_screen_prefs(void) {
    HKEY src, dst; int n = 0;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Inutan\\OverField", 0, KEY_READ, &src) != ERROR_SUCCESS) return 0;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Rozefield\\Rozefield", 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &dst, NULL) != ERROR_SUCCESS) { RegCloseKey(src); return 0; }
    for (DWORD i = 0;; i++) {
        wchar_t name[512]; DWORD nl = 512, type, dl = 0;
        if (RegEnumValueW(src, i, name, &nl, NULL, &type, NULL, &dl) != ERROR_SUCCESS) break;
        if (wcsncmp(name, L"Screenmanager", 13) && wcsncmp(name, L"UnitySelectMonitor", 18) && wcsncmp(name, L"UnityGraphicsQuality", 20)) continue;
        if (RegQueryValueExW(dst, name, NULL, NULL, NULL, NULL) == ERROR_SUCCESS) continue;   /* already its own */
        BYTE *data = (BYTE *)malloc(dl + 2); DWORD dl2 = dl; nl = 512;
        if (RegEnumValueW(src, i, name, &nl, NULL, &type, data, &dl2) == ERROR_SUCCESS && RegSetValueExW(dst, name, 0, type, data, dl2) == ERROR_SUCCESS) n++;
        free(data);
    }
    RegCloseKey(src); RegCloseKey(dst); return n;
}
static void ini_w(const wchar_t *ini, const char *sec, const char *key, const char *val) {
    char a[MAX_PATH * 4]; WideCharToMultiByte(CP_ACP, 0, ini, -1, a, sizeof a, NULL, NULL);
    WritePrivateProfileStringA(sec, key, val, a);
}
static int w_local;
static int patch_server(const wchar_t *dir, const char *addr, const char *target) {
    wchar_t ini[MAX_PATH * 2]; cat(ini, dir, F_SDKINI);
    ini_w(ini, "server", "ip", "127.0.0.1");                  /* the game's own settings: this PC, where the link listens */
    if (!addr[0]) return 1;                                   /* no server yet: the login window asks */
    ini_w(ini, "link", "target", target);                     /* where the link carries the game (invite code already turned into its address) */
    ini_w(ini, "server", "address", addr);                    /* the login window's chosen server */
    wchar_t f[MAX_PATH * 2]; cat(f, dir, F_SERVERS);
    int here = !strcmp(addr, "127.0.0.1");
    char js[1200]; snprintf(js, sizeof js, "{\"format\": \"rozefield-servers/1\", \"default\": \"%s\", \"servers\": [{\"name\": \"%s\", \"address\": \"%s\"}%s]}\n",
                            addr, here ? "This PC" : addr, addr, w_local && !here ? ", {\"name\": \"This PC\", \"address\": \"127.0.0.1\"}" : "");
    return spill(f, js, (DWORD)strlen(js));
}

/* ---------------------------------------------------------------- the work */
static wchar_t w_game[MAX_PATH * 2], w_dest[MAX_PATH * 2];
static char w_addr[256], w_target[256];
static int w_copy;   /* 1 = copy the game first, 0 = the copy is already there: just set it up again */
/* w_local (above): a Rozefield server answers on this PC, so "This PC" goes in the copy's server list too */
static DWORD WINAPI work(LPVOID a) {
    (void)a; int ok = 0; wchar_t why[320] = L"", bad[MAX_PATH * 2] = L"";
    const wchar_t *dir = w_dest;
    if (w_copy) {
        int files = 0; g_total = tree_size(w_game, &files); g_done = g_filebase = 0;
        wchar_t gb[32]; fmt_gb(gb, g_total);
        post_log(L"Copying %d files (%ls) from %ls to %ls ...", files, gb, w_game, w_dest);
        int cr = SHCreateDirectoryExW(NULL, w_dest, NULL);   /* the folder and any missing folders above it */
        if (cr != ERROR_SUCCESS && cr != ERROR_ALREADY_EXISTS && cr != ERROR_FILE_EXISTS) { post_log(L"Can't make the folder %ls (error %d).", w_dest, cr); goto done; }
        if (!tree_copy(w_game, w_dest, bad)) {
            if (g_cancel) post_log(L"Stopped. The unfinished copy is in %ls (choose it again and copy again, or delete it).", w_dest);
            else post_log(L"Copying stopped at %ls. Is the disk full, or the game open? Nothing in your own game was changed.", bad);
            goto done;
        }
        if (!g_cli) PostMessageW(g_win, WM_PROG, 1000, 0);
        post_log(L"Copied.");
    }
    if (put_back(dir)) post_log(L"The copy started from changed files: put the official ones back first.");
    post_log(L"Setting up the copy for Rozefield ...");
    {   wchar_t f[MAX_PATH * 2]; cat(f, dir, F_LOGIN);
        if (!exists(f)) { post_log(L"This game has no login window (launcher_Data\\Plugins\\Win\\PCSDK_release\\PCSDKUI.exe). Is it OverField?"); goto done; }
        if (!keep_orig(f) || !write_res(RES_LOGIN, f)) { post_log(L"Couldn't put in the Rozefield login window. Is the copy's game open?"); goto done; }
        post_log(L"  login window: the Rozefield login (official kept as PCSDKUI.exe.orig)"); }
    {   wchar_t f[MAX_PATH * 2]; cat(f, dir, F_LINK);
        if (exists(f) && !keep_orig(f)) { post_log(L"Couldn't keep the winhttp.dll that was there."); goto done; }
        if (!write_res(RES_LINK, f)) { post_log(L"Couldn't put in the Rozefield link (winhttp.dll)."); goto done; }
        post_log(L"  Rozefield link: winhttp.dll (carries the game to the server picked in the login window)"); }
    if (!patch_server(dir, w_addr, w_target)) { post_log(L"Couldn't write the server list (rozefield_servers.json)."); goto done; }
    if (w_addr[0]) post_log(L"  default server: %hs", w_addr); else post_log(L"  no default server: pick one in the login window");
    if (!patch_config(dir)) { post_log(L"Couldn't change StreamingAssets\\Config.txt."); goto done; }
    post_log(L"  Config.txt: RemoteServerIP = 127.0.0.1");
    if (!patch_lookup(dir, why)) { post_log(L"Couldn't change the address lookup (global-metadata.dat): %ls.", why); goto done; }
    post_log(L"  address lookup (global-metadata.dat): 8.134.240.36 -> 127.0.0.1");
    if (!patch_dispatch(dir, why)) { post_log(L"Couldn't change the dispatch address (data.unity3d): %ls.", why); goto done; }
    post_log(L"  dispatch address (data.unity3d): -> http://127.0.0.1:18881");
    if (!patch_appinfo(dir)) { post_log(L"Couldn't change app.info."); goto done; }
    post_log(L"  app.info: Rozefield (its own settings; it can run beside the official game)");
    if (copy_screen_prefs()) post_log(L"  window settings taken over from your official game");
    {   wchar_t f[MAX_PATH * 2]; cat(f, dir, F_MARK); SYSTEMTIME t; GetLocalTime(&t);
        char m[600]; snprintf(m, sizeof m, "[patch]\r\ntool=Overfield Patcher 1.0\r\ndate=%04d-%02d-%02d %02d:%02d\r\nserver=%s\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, w_addr);
        spill(f, m, (DWORD)strlen(m)); }
    ok = 1;
    post_log(L"Done. Play with %ls\\launcher.exe (or press Play). Your own game is unchanged.", dir);
done:
    if (!g_cli) PostMessageW(g_win, WM_DONE, ok, 0);
    InterlockedExchange(&g_busy, 0); return ok;
}
static DWORD WINAPI check_thread(LPVOID a) {
    char *t = (char *)a; char host[256], name[96], ver[96], online[16]; int port = atoi(t + 256); snprintf(host, sizeof host, "%s", t);
    int r = probe_server(host, port, name, ver, online);
    wchar_t *m = (wchar_t *)malloc(600 * sizeof(wchar_t));
    if (r == 1) swprintf(m, 600, L"Server found: %hs  \x00B7  %hs online  \x00B7  data %hs", name, online[0] ? online : "0", ver);
    else if (r == -1) swprintf(m, 600, L"Can't find the name %hs. Check the spelling (or use the invite code).", host);
    else swprintf(m, 600, L"No answer from %hs right now (server off, or its port 18880 isn't open). The copy can still be set to it.", host);
    PostMessageW(g_win, WM_SRVINFO, r, (LPARAM)m); free(t); return 0;
}

/* ---------------------------------------------------------------- UI */
static void get_text(HWND h, wchar_t *out, int n) { GetWindowTextW(h, out, n); }
static void save_settings(void) {
    wchar_t t[MAX_PATH * 2];
    get_text(g_eGame, t, MAX_PATH * 2); WritePrivateProfileStringW(L"patcher", L"game", t, g_ini);
    get_text(g_eDest, t, MAX_PATH * 2); WritePrivateProfileStringW(L"patcher", L"copy", t, g_ini);
    get_text(g_eSrv, t, MAX_PATH * 2); WritePrivateProfileStringW(L"patcher", L"server", t, g_ini);
}
static void default_dest(const wchar_t *game, wchar_t *out) {
    wchar_t p[MAX_PATH * 2]; wcscpy(p, game); trim_slash(p); wchar_t *sl = wcsrchr(p, L'\\');
    if (sl) *sl = 0; if (wcslen(p) == 2) wcscat(p, L"\\");
    swprintf(out, MAX_PATH * 2, L"%ls%lsOverField Rozefield", p, p[wcslen(p) - 1] == L'\\' ? L"" : L"\\");
}
static LONGLONG g_gamesize;
static void refresh_game(int set_dest) {
    wchar_t g[MAX_PATH * 2]; get_text(g_eGame, g, MAX_PATH * 2); full_path(g);
    g_gamesize = 0;
    if (!g[0]) { SetWindowTextW(g_gInfo, L"Choose your OverField game folder (the one with launcher.exe), or press a Find button."); return; }
    if (!has_game(g)) { SetWindowTextW(g_gInfo, L"No launcher.exe and launcher_Data in this folder."); return; }
    char v[64]; game_version(g, v, sizeof v); g_gamesize = tree_size(g, NULL);
    wchar_t gb[32], m[400]; fmt_gb(gb, g_gamesize);
    if (!is_global(g)) swprintf(m, 400, L"OverField %hs  \x00B7  not the Global (Steam) game (no PCSDK login: the China / bilibili build?). Rozefield needs the Global game", v[0] ? v : "");
    else if (!strcmp(v, GAME_VERSION)) swprintf(m, 400, L"OverField %hs  \x00B7  %ls  \x00B7  the version Rozefield servers use", v, gb);
    else swprintf(m, 400, L"OverField %hs  \x00B7  %ls  \x00B7  Rozefield servers use %hs (the last Steam build): this one may not connect", v[0] ? v : "(unknown)", gb, GAME_VERSION);
    SetWindowTextW(g_gInfo, m);
    if (set_dest) { wchar_t d[MAX_PATH * 2]; default_dest(g, d); SetWindowTextW(g_eDest, d); }
}
static void refresh_dest(void) {
    wchar_t d[MAX_PATH * 2], root[MAX_PATH * 2], m[500]; get_text(g_eDest, d, MAX_PATH * 2); full_path(d);
    if (!d[0]) { SetWindowTextW(g_dInfo, L"Choose where the copy goes."); EnableWindow(g_bUndo, FALSE); EnableWindow(g_bPlay, FALSE); EnableWindow(g_bOpen, FALSE); return; }
    wcscpy(root, d); ULARGE_INTEGER fr; int got = 0;
    for (;;) {   /* the nearest folder that exists (the copy's folder may not exist yet) */
        if (wcslen(root) == 2 && root[1] == L':') wcscat(root, L"\\");
        if ((got = GetDiskFreeSpaceExW(root, &fr, NULL, NULL)) != 0) break;
        wchar_t *sl = wcsrchr(root, L'\\'); if (!sl || wcslen(root) <= 3) break; *sl = 0;
    }
    wchar_t fgb[32] = L"?", ngb[32] = L"?"; if (got) fmt_gb(fgb, (LONGLONG)fr.QuadPart);
    int there = has_game(d); wchar_t mk[MAX_PATH * 2]; cat(mk, d, F_MARK); int patched = exists(mk);
    if (there) swprintf(m, 500, L"A game copy is already here%ls  \x00B7  %ls free on %lc:", patched ? L" (set up for Rozefield)" : L"", fgb, d[0]);
    else if (g_gamesize) { fmt_gb(ngb, g_gamesize + (400LL << 20)); swprintf(m, 500, L"The copy needs about %ls  \x00B7  %ls free on %lc:%ls", ngb, fgb, d[0], got && (LONGLONG)fr.QuadPart < g_gamesize + (400LL << 20) ? L"  \x00B7  not enough space" : L""); }
    else swprintf(m, 500, L"%ls free on %lc:", fgb, d[0]);
    SetWindowTextW(g_dInfo, m);
    EnableWindow(g_bUndo, !g_busy && there && patched); EnableWindow(g_bPlay, !g_busy && there && patched); EnableWindow(g_bOpen, is_dir(d));
}
static void browse(HWND edit, const wchar_t *title, int for_dest) {
    BROWSEINFOW bi = {0}; bi.hwndOwner = g_win; bi.lpszTitle = title; bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST id = SHBrowseForFolderW(&bi); if (!id) return;
    wchar_t p[MAX_PATH]; if (SHGetPathFromIDListW(id, p)) {
        trim_slash(p);
        if (for_dest && !has_game(p)) {   /* a parent folder was picked: the copy is a new folder inside it */
            wchar_t d[MAX_PATH * 2]; swprintf(d, MAX_PATH * 2, L"%ls%lsOverField Rozefield", p, p[wcslen(p) - 1] == L'\\' ? L"" : L"\\");
            DWORD a = GetFileAttributesW(p); int empty = 1; wchar_t pat[MAX_PATH * 2]; cat(pat, p, L"\\*"); WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd);
            if (h != INVALID_HANDLE_VALUE) { do { if (wcscmp(fd.cFileName, L".") && wcscmp(fd.cFileName, L"..")) empty = 0; } while (empty && FindNextFileW(h, &fd)); FindClose(h); }
            (void)a; SetWindowTextW(edit, empty ? p : d);
        } else SetWindowTextW(edit, p);
    }
    CoTaskMemFree(id);
}
static void set_busy(int b) {
    InterlockedExchange(&g_busy, b);
    EnableWindow(g_eGame, !b); EnableWindow(g_eDest, !b); EnableWindow(g_eSrv, !b);
    int ids[] = {ID_GAMEB, ID_STEAM, ID_LAUNCHER, ID_DESTB, ID_CHECK};
    for (int i = 0; i < 5; i++) EnableWindow(GetDlgItem(g_win, ids[i]), !b);
    SetWindowTextW(g_bGo, b ? L"Stop" : L"Make Rozefield copy");
    refresh_dest();
}
static void go(void) {
    if (g_busy) { InterlockedExchange(&g_cancel, 1); return; }
    wchar_t g[MAX_PATH * 2], d[MAX_PATH * 2], s[300]; get_text(g_eGame, g, MAX_PATH * 2); get_text(g_eDest, d, MAX_PATH * 2); get_text(g_eSrv, s, 300);
    full_path(g); full_path(d);
    if (!has_game(g)) { MessageBoxW(g_win, L"Choose your OverField game folder first (the one with launcher.exe and launcher_Data).", APPNAME, MB_ICONINFORMATION); return; }
    if (!d[0] || wcslen(d) <= 3) { MessageBoxW(g_win, L"Choose a folder for the copy (not a whole drive).", APPNAME, MB_ICONINFORMATION); return; }
    if (inside(d, g) || inside(g, d)) { MessageBoxW(g_win, L"The copy must go in its own folder, outside your game folder.\n\nThis tool never changes your own game.", APPNAME, MB_ICONWARNING); return; }
    char host[256]; int port;
    int sr = clean_server(s, w_addr, w_target, host, &port);
    if (sr < 0) { MessageBoxW(g_win, L"The server should be an invite code (RZ-XXXX-XXX), a name (example.duckdns.org) or an address (1.2.3.4 or 1.2.3.4:18880).", APPNAME, MB_ICONINFORMATION); return; }
    if (!is_global(g)) { MessageBoxW(g_win, L"This game has no PCSDK login window (launcher_Data\\Plugins\\Win\\PCSDK_release), so it is not the Global OverField (it looks like the China / bilibili build).\n\nRozefield servers need the Global game: the Steam OverField, version " TEXT(GAME_VERSION) L".", APPNAME, MB_ICONWARNING); return; }
    char v[64]; game_version(g, v, sizeof v);
    if (strcmp(v, GAME_VERSION)) {
        wchar_t q[600]; swprintf(q, 600, L"This game is version %hs.\n\nRozefield servers use %hs (the last Steam build). A copy of another version may not connect (the server says the version doesn't match).\n\nMake the copy anyway?", v[0] ? v : "(unknown)", GAME_VERSION);
        if (MessageBoxW(g_win, q, APPNAME, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    }
    if (game_running(g)) { MessageBoxW(g_win, L"Close OverField first (the game and its login window).", APPNAME, MB_ICONINFORMATION); return; }
    w_copy = 1;
    if (has_game(d)) {
        if (game_running(d)) { MessageBoxW(g_win, L"The copy is open. Close it first.", APPNAME, MB_ICONINFORMATION); return; }
        int r = MessageBoxW(g_win, L"A game copy is already in this folder.\n\nYes: keep it and set it up again (fast, uses the server typed here).\nNo: copy your game again over it.", APPNAME, MB_YESNOCANCEL | MB_ICONQUESTION);
        if (r == IDCANCEL) return;
        w_copy = r == IDNO;
    } else if (is_dir(d)) {
        wchar_t pat[MAX_PATH * 2]; cat(pat, d, L"\\*"); WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW(pat, &fd); int empty = 1;
        if (h != INVALID_HANDLE_VALUE) { do { if (wcscmp(fd.cFileName, L".") && wcscmp(fd.cFileName, L"..")) empty = 0; } while (empty && FindNextFileW(h, &fd)); FindClose(h); }
        if (!empty) { MessageBoxW(g_win, L"That folder already has other files. Choose a new or empty folder for the copy.", APPNAME, MB_ICONINFORMATION); return; }
    }
    if (w_copy) {
        LONGLONG need = g_gamesize ? g_gamesize : tree_size(g, NULL); need += 400LL << 20;
        wchar_t root[4] = {d[0], L':', L'\\', 0}; ULARGE_INTEGER fr;
        if (d[1] == L':' && GetDiskFreeSpaceExW(root, &fr, NULL, NULL) && (LONGLONG)fr.QuadPart < need) {
            wchar_t a[32], b[32], q[300]; fmt_gb(a, need); fmt_gb(b, (LONGLONG)fr.QuadPart);
            swprintf(q, 300, L"Not enough space on %lc: (needs %ls, %ls free). Choose another place for the copy.", d[0], a, b);
            MessageBoxW(g_win, q, APPNAME, MB_ICONWARNING); return;
        }
    }
    w_local = 0;
    {   HCURSOR old = SetCursor(LoadCursor(NULL, IDC_WAIT)); char nm[96], vr[96], on[16];
        w_local = probe_server("127.0.0.1", 0, nm, vr, on) == 1;   /* a Rozefield server on this PC */
        int tr = sr == 1 ? probe_server(host, port, nm, vr, on) : 1;
        SetCursor(old);
        if (tr == -1) { wchar_t q[400]; swprintf(q, 400, L"Can't find the name %hs. Check the spelling, or use the server's invite code (RZ-XXXX-XXX).", host); MessageBoxW(g_win, q, APPNAME, MB_ICONINFORMATION); return; }
        if (tr == 1 && sr == 1) { wchar_t q[300]; swprintf(q, 300, L"Server found: %hs (%hs online).", nm, on[0] ? on : "0"); SetWindowTextW(g_sInfo, q); }
        if (tr == 0 && strcmp(host, "127.0.0.1") && w_local) {
            wchar_t q[700]; swprintf(q, 700, L"%hs doesn't answer from this PC, but a Rozefield server is running on this PC.\n\n"
                L"(A server's internet name often can't be reached from its own home network: the router doesn't loop it back, or port 18880 isn't forwarded.)\n\n"
                L"Yes: make \"This PC\" (127.0.0.1) the copy's default server.\nNo: keep %hs (\"This PC\" is still in the copy's server list).", w_addr, w_addr);
            int r = MessageBoxW(g_win, q, APPNAME, MB_YESNOCANCEL | MB_ICONQUESTION);
            if (r == IDCANCEL) return;
            if (r == IDYES) { strcpy(w_addr, "127.0.0.1"); strcpy(w_target, "127.0.0.1"); }
        } else if (tr == 0) {
            wchar_t q[600]; swprintf(q, 600, L"No answer from %hs right now (the server is off, or its port 18880 isn't open to the internet).\n\nSet the copy to it anyway? You can pick another server later in the copy's login window.", w_addr);
            if (MessageBoxW(g_win, q, APPNAME, MB_YESNO | MB_ICONQUESTION) != IDYES) return;
        }
    }
    if (sr == 0 && MessageBoxW(g_win, L"No server typed.\n\nThe copy will ask for a server in its login window (invite code, name or address). Go on?", APPNAME, MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return;
    wcscpy(w_game, g); wcscpy(w_dest, d); save_settings();
    InterlockedExchange(&g_cancel, 0); SendMessageW(g_prog, PBM_SETPOS, 0, 0);
    set_busy(1);
    CloseHandle(CreateThread(NULL, 0, work, NULL, 0, NULL));
}
static void undo(void) {
    wchar_t d[MAX_PATH * 2], g[MAX_PATH * 2]; get_text(g_eDest, d, MAX_PATH * 2); get_text(g_eGame, g, MAX_PATH * 2); full_path(d); full_path(g);
    if (!has_game(d)) return;
    if (game_running(d)) { MessageBoxW(g_win, L"The copy is open. Close it first.", APPNAME, MB_ICONINFORMATION); return; }
    wchar_t q[MAX_PATH * 2 + 200]; swprintf(q, MAX_PATH * 2 + 200, L"Put the official files back in this copy?\n\n%ls\n\nIt will log in to the official servers again (nothing is deleted from your account).", d);
    if (MessageBoxW(g_win, q, APPNAME, MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return;
    int n = put_back(d);
    wchar_t m[200]; swprintf(m, 200, n ? L"Undone in %ls: %d file(s) put back as they came." : L"Nothing to undo in %ls.", d, n); log_now(m);
    refresh_dest();
}
static void play(void) {
    wchar_t d[MAX_PATH * 2], exe[MAX_PATH * 2]; get_text(g_eDest, d, MAX_PATH * 2); full_path(d); cat(exe, d, L"\\launcher.exe");
    if (game_running(d)) { log_now(L"The copy is already open."); return; }
    ShellExecuteW(g_win, L"open", exe, NULL, d, SW_SHOWNORMAL); log_now(L"Starting the copy. Log in (or make an account) in the Rozefield login window.");
}

static HWND mk(const wchar_t *cls, const wchar_t *txt, DWORD style, int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(!wcscmp(cls, L"EDIT") && !(style & ES_READONLY) ? WS_EX_CLIENTEDGE : (!wcscmp(cls, L"EDIT") ? WS_EX_CLIENTEDGE : 0),
                             cls, txt, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h), g_win, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE); return c;
}
static void build_ui(void) {
    HWND t = mk(L"STATIC", L"Overfield Patcher", 0, 16, 10, 400, 30, 0); SendMessageW(t, WM_SETFONT, (WPARAM)g_fontT, TRUE);
    mk(L"STATIC", L"A copy of your OverField that plays on Rozefield. Your own game is never changed.", SS_LEFTNOWORDWRAP | SS_ENDELLIPSIS, 16, 42, 620, 20, 0);
    HWND h1 = mk(L"STATIC", L"1.  Your OverField game  (the folder with launcher.exe)", 0, 16, 74, 600, 20, 0); SendMessageW(h1, WM_SETFONT, (WPARAM)g_fontB, TRUE);
    g_eGame = mk(L"EDIT", L"", ES_AUTOHSCROLL, 16, 96, 520, 24, ID_GAME);
    mk(L"BUTTON", L"Browse\x2026", BS_PUSHBUTTON, 544, 95, 92, 26, ID_GAMEB);
    mk(L"BUTTON", L"Find Steam game", BS_PUSHBUTTON, 16, 126, 150, 26, ID_STEAM);
    mk(L"BUTTON", L"Find OverField launcher game", BS_PUSHBUTTON, 174, 126, 210, 26, ID_LAUNCHER);
    g_gInfo = mk(L"STATIC", L"", SS_LEFTNOWORDWRAP | SS_ENDELLIPSIS, 16, 158, 620, 20, ID_GINFO);
    HWND h2 = mk(L"STATIC", L"2.  Where the copy goes", 0, 16, 190, 600, 20, 0); SendMessageW(h2, WM_SETFONT, (WPARAM)g_fontB, TRUE);
    g_eDest = mk(L"EDIT", L"", ES_AUTOHSCROLL, 16, 212, 520, 24, ID_DEST);
    mk(L"BUTTON", L"Browse\x2026", BS_PUSHBUTTON, 544, 211, 92, 26, ID_DESTB);
    g_dInfo = mk(L"STATIC", L"", SS_LEFTNOWORDWRAP | SS_ENDELLIPSIS, 16, 242, 620, 20, ID_DINFO);
    HWND h3 = mk(L"STATIC", L"3.  Server  (optional: players can switch servers later in the login window)", 0, 16, 274, 620, 20, 0); SendMessageW(h3, WM_SETFONT, (WPARAM)g_fontB, TRUE);
    g_eSrv = mk(L"EDIT", L"", ES_AUTOHSCROLL, 16, 296, 520, 24, ID_SRV);
    SendMessageW(g_eSrv, EM_SETCUEBANNER, TRUE, (LPARAM)L"Invite code (RZ-XXXX-XXX), name or address");
    mk(L"BUTTON", L"Check", BS_PUSHBUTTON, 544, 295, 92, 26, ID_CHECK);
    g_sInfo = mk(L"STATIC", L"Ask the server's owner for the invite code or address. Leave empty to choose in the login window.", SS_LEFTNOWORDWRAP | SS_ENDELLIPSIS, 16, 326, 620, 20, ID_SINFO);
    g_bGo = mk(L"BUTTON", L"Make Rozefield copy", BS_DEFPUSHBUTTON, 16, 360, 200, 34, ID_GO);
    g_bUndo = mk(L"BUTTON", L"Undo on the copy", BS_PUSHBUTTON, 224, 360, 140, 34, ID_UNDO);
    g_bOpen = mk(L"BUTTON", L"Open folder", BS_PUSHBUTTON, 372, 360, 120, 34, ID_OPEN);
    g_bPlay = mk(L"BUTTON", L"Play", BS_PUSHBUTTON, 500, 360, 136, 34, ID_PLAY);
    g_prog = CreateWindowExW(0, PROGRESS_CLASSW, NULL, WS_CHILD | WS_VISIBLE, S(16), S(402), S(620), S(14), g_win, (HMENU)ID_PROG, NULL, NULL);
    SendMessageW(g_prog, PBM_SETRANGE32, 0, 1000);
    g_log = mk(L"EDIT", L"", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL, 16, 424, 620, 170, ID_LOG);
}
static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_COMMAND: {
        int id = LOWORD(w), code = HIWORD(w);
        if (id == ID_GAMEB) { browse(g_eGame, L"Choose your OverField game folder (the one with launcher.exe)", 0); }
        else if (id == ID_DESTB) { browse(g_eDest, L"Where should the copy go? Pick an empty folder, or a folder to put \"OverField Rozefield\" in.", 1); refresh_dest(); }
        else if (id == ID_STEAM || id == ID_LAUNCHER) {
            wchar_t p[MAX_PATH];
            if (id == ID_STEAM ? find_steam(p) : find_launcher_game(p)) SetWindowTextW(g_eGame, p);
            else MessageBoxW(h, id == ID_STEAM ? L"OverField wasn't found in your Steam libraries. Use Browse." : L"The OverField launcher's game wasn't found. Use Browse.", APPNAME, MB_ICONINFORMATION);
        }
        else if (id == ID_GAME && code == EN_KILLFOCUS) { refresh_game(0); refresh_dest(); }
        else if (id == ID_GAME && code == EN_CHANGE) {
            wchar_t g[MAX_PATH * 2]; get_text(g_eGame, g, MAX_PATH * 2); full_path(g);
            if (has_game(g)) { wchar_t d[MAX_PATH * 2]; get_text(g_eDest, d, MAX_PATH * 2); refresh_game(!d[0] || GetFocus() != g_eGame); refresh_dest(); }
        }
        else if (id == ID_DEST && (code == EN_KILLFOCUS || code == EN_CHANGE)) refresh_dest();
        else if (id == ID_SRV && code == EN_CHANGE) SetWindowTextW(g_sInfo, L"");
        else if (id == ID_CHECK) {
            wchar_t s[300]; get_text(g_eSrv, s, 300); char addr[256], target[256], host[256]; int port;
            int r = clean_server(s, addr, target, host, &port);
            if (r <= 0) { SetWindowTextW(g_sInfo, r < 0 ? L"That isn't an invite code, name or address." : L"Type the server first."); break; }
            SetWindowTextW(g_sInfo, L"Asking the server\x2026");
            char *t = (char *)calloc(300, 1); snprintf(t, 256, "%s", host); snprintf(t + 256, 16, "%d", port);
            CloseHandle(CreateThread(NULL, 0, check_thread, t, 0, NULL));
        }
        else if (id == ID_GO) go();
        else if (id == ID_UNDO) undo();
        else if (id == ID_PLAY) play();
        else if (id == ID_OPEN) { wchar_t d[MAX_PATH * 2]; get_text(g_eDest, d, MAX_PATH * 2); full_path(d); ShellExecuteW(h, L"open", d, NULL, NULL, SW_SHOWNORMAL); }
        return 0; }
    case WM_LOG: log_now((wchar_t *)l); free((void *)l); return 0;
    case WM_PROG: SendMessageW(g_prog, PBM_SETPOS, w, 0); return 0;
    case WM_SRVINFO: SetWindowTextW(g_sInfo, (wchar_t *)l); free((void *)l); return 0;
    case WM_DONE:
        set_busy(0); SendMessageW(g_prog, PBM_SETPOS, w ? 1000 : 0, 0);
        if (w) MessageBoxW(h, L"The Rozefield copy is ready.\n\nPress Play (or start launcher.exe in the copy). Log in or make an account in the Rozefield login window; you can switch servers there.", APPNAME, MB_ICONINFORMATION);
        return 0;
    case WM_CTLCOLORSTATIC: {
        HWND c = (HWND)l; HDC dc = (HDC)w; SetBkMode(dc, TRANSPARENT);
        if (c == g_gInfo || c == g_dInfo || c == g_sInfo) SetTextColor(dc, RGB(90, 96, 110));
        if (c == g_log) { SetBkColor(dc, RGB(255, 255, 255)); return (LRESULT)GetStockObject(WHITE_BRUSH); }
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW); }
    case WM_CLOSE:
        if (g_busy && MessageBoxW(h, L"A copy is being made. Stop and close?", APPNAME, MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;
        InterlockedExchange(&g_cancel, 1); save_settings(); DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
/* command line (scripts and tests), log to stdout or to --log <file>:
     "Overfield Patcher.exe" --copy <game folder> <copy folder> [server]     copy (or set up again if the copy exists) and patch
     "Overfield Patcher.exe" --undo <copy folder>                            put the official files back in a copy */
static int cli(int argc, wchar_t **argv) {
    const wchar_t *logp = NULL;
    for (int i = 1; i + 1 < argc; i++) if (!wcscmp(argv[i], L"--log")) logp = argv[i + 1];
    g_cli = logp ? _wfopen(logp, L"w") : NULL;
    if (!g_cli) { AttachConsole(ATTACH_PARENT_PROCESS); g_cli = stdout; }
    if (!wcscmp(argv[1], L"--undo") && argc > 2) {
        wcscpy(w_dest, argv[2]); full_path(w_dest);
        if (!has_game(w_dest)) { post_log(L"no game in %ls", w_dest); return 2; }
        post_log(L"Undone: %d file(s) put back.", put_back(w_dest)); return 0;
    }
    if (wcscmp(argv[1], L"--copy") || argc < 4) { post_log(L"usage: --copy <game> <copy> [server] | --undo <copy>  [--log file]"); return 2; }
    wcscpy(w_game, argv[2]); wcscpy(w_dest, argv[3]); full_path(w_game); full_path(w_dest);
    char host[256]; int port;
    if (clean_server(argc > 4 && wcscmp(argv[4], L"--log") ? argv[4] : L"", w_addr, w_target, host, &port) < 0) { post_log(L"bad server"); return 2; }
    if (!has_game(w_game)) { post_log(L"no game in %ls", w_game); return 2; }
    if (!is_global(w_game)) { post_log(L"not the Global OverField (no PCSDK login window)"); return 2; }
    { char nm[96], vr[96], on[16]; w_local = probe_server("127.0.0.1", 0, nm, vr, on) == 1; }
    if (inside(w_dest, w_game) || inside(w_game, w_dest)) { post_log(L"the copy must be outside the game folder"); return 2; }
    w_copy = !has_game(w_dest);
    return work(NULL) ? 0 : 1;
}
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE hp, PWSTR cmd, int show) {
    (void)hp; (void)cmd;
    { int argc; wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
      if (argv && argc > 1 && argv[1][0] == L'-' && argv[1][1] == L'-') { WSADATA wd0; WSAStartup(MAKEWORD(2, 2), &wd0); return cli(argc, argv); } }
    SetProcessDPIAware();
    INITCOMMONCONTROLSEX ic = {sizeof ic, ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES}; InitCommonControlsEx(&ic);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    WSADATA wd; WSAStartup(MAKEWORD(2, 2), &wd);
    GetModuleFileNameW(NULL, g_exedir, MAX_PATH); wchar_t *sl = wcsrchr(g_exedir, L'\\'); if (sl) sl[1] = 0;
    swprintf(g_ini, MAX_PATH, L"%lsOverfield Patcher.ini", g_exedir);
    { HDC dc = GetDC(NULL); g_dpi = GetDeviceCaps(dc, LOGPIXELSX); ReleaseDC(NULL, dc); if (g_dpi < 96) g_dpi = 96; }
    g_font = CreateFontW(-S(14), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fontB = CreateFontW(-S(14), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fontT = CreateFontW(-S(24), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    WNDCLASSEXW wc = {sizeof wc}; wc.lpfnWndProc = wndproc; wc.hInstance = hi; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW); wc.lpszClassName = L"OverfieldPatcher";
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)); if (!wc.hIcon) wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    RegisterClassExW(&wc);
    RECT r = {0, 0, S(652), S(610)}; DWORD st = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX; AdjustWindowRect(&r, st, FALSE);
    g_win = CreateWindowExW(0, wc.lpszClassName, APPNAME L" (by RozenCrimsonvale)", st, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, NULL, NULL, hi, NULL);
    build_ui();
    wchar_t t[MAX_PATH * 2];
    GetPrivateProfileStringW(L"patcher", L"game", L"", t, MAX_PATH * 2, g_ini);
    if (!t[0] || !has_game(t)) { if (!find_steam(t)) find_launcher_game(t); }
    SetWindowTextW(g_eGame, t);
    GetPrivateProfileStringW(L"patcher", L"copy", L"", t, MAX_PATH * 2, g_ini); if (t[0]) SetWindowTextW(g_eDest, t);
    GetPrivateProfileStringW(L"patcher", L"server", L"", t, MAX_PATH * 2, g_ini); SetWindowTextW(g_eSrv, t);
    SetWindowTextW(g_sInfo, L"Ask the server's owner for the invite code or address. Leave empty to choose in the login window.");
    { wchar_t d[MAX_PATH * 2]; get_text(g_eDest, d, MAX_PATH * 2); refresh_game(!d[0]); refresh_dest(); }
    log_now(L"Your own game is only read. Everything is changed in the copy, and each changed file keeps its original as .orig.");
    ShowWindow(g_win, show); UpdateWindow(g_win);
    MSG msg; while (GetMessageW(&msg, NULL, 0, 0)) { if (!IsDialogMessageW(g_win, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); } }
    return 0;
}
