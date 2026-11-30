/* Overfield Server.exe - the server's control panel. Starts rozefield_server.py in the background (no console window)
 * and talks to it through its owner API (/admin/..., this PC only, token in save\admin_token.txt):
 * players online/offline, reset / clear password, rename, GM commands, mail, chat log, kick, ban, mute,
 * reclaim an old official id, import a backup, and the live log with filters.
 * If the server is already running (start_server.bat) the panel attaches to it.
 * Connect: control a Overfield Server on another device (Linux box, VPS, another PC) with its admin password; every
 * request is signed (HMAC-SHA256, key from PBKDF2 of the password), the password itself is never sent.
 * Hosting: display name, fixed server name, router ports, download link, home-network discovery, start with Windows.
 * Imports (review / undo), Move server (export / import everything), Game package (Rozefield.zip for players).
 * --background (used by "start with Windows"): start the server and stay in the tray.
 *
 * Window: resizable (edges, maximize, Windows Snap; size and place remembered), Light / Dark / Auto theme (top bar).
 * Build: zig cc -target x86_64-windows-gnu -O2 rozefield_panel.c panel.rc -o "Overfield Server.exe"
 *        -lws2_32 -lcomdlg32 -lshell32 -luser32 -lgdi32 -lmsimg32 -lbcrypt -ladvapi32 -liphlpapi -Wl,--subsystem,windows
 */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <ctype.h>
#include <stdarg.h>
#include <bcrypt.h>
#include <time.h>
#include <richedit.h>
#include <iphlpapi.h>

#define WW 1180
#define WH 760
#define SB 200          /* sidebar width */
#define X0 (SB + 24)    /* main area */
/* Colours come from the active theme (light / dark; Auto follows Windows). */
typedef struct { COLORREF ink, panel, line, tile, acc, acch, accsoft, ok, bad, warn, txt, mute, field, sel, dis, log[6]; } Theme;
static const Theme TH_LIGHT = {RGB(244, 246, 248), RGB(255, 255, 255), RGB(218, 222, 230), RGB(238, 240, 244), RGB(19, 181, 197), RGB(14, 156, 171),
    RGB(222, 244, 247), RGB(38, 166, 104), RGB(210, 56, 66), RGB(206, 126, 14), RGB(30, 34, 44), RGB(104, 110, 126), RGB(240, 242, 246),
    RGB(212, 241, 245), RGB(176, 181, 192), {RGB(60, 64, 78), RGB(200, 40, 50), RGB(28, 136, 64), RGB(166, 116, 0), RGB(30, 96, 200), RGB(176, 60, 170)}};
static const Theme TH_DARK = {RGB(21, 25, 31), RGB(30, 35, 43), RGB(50, 58, 70), RGB(41, 48, 58), RGB(19, 181, 197), RGB(46, 202, 216),
    RGB(24, 58, 66), RGB(72, 200, 132), RGB(240, 100, 108), RGB(238, 172, 64), RGB(230, 234, 240), RGB(152, 161, 176), RGB(39, 45, 55),
    RGB(26, 72, 82), RGB(88, 96, 110), {RGB(196, 202, 212), RGB(250, 124, 132), RGB(104, 212, 144), RGB(236, 192, 96), RGB(124, 172, 250), RGB(226, 132, 222)}};
static Theme g_t;
static int g_theme_mode, g_dark;   /* mode 0 = Auto (Windows setting), 1 = Light, 2 = Dark */
#define C_INK g_t.ink
#define C_PANEL g_t.panel
#define C_LINE g_t.line
#define C_TILE g_t.tile
#define C_ACC g_t.acc
#define C_OK g_t.ok
#define C_BAD g_t.bad
#define C_TXT g_t.txt
#define C_MUTE g_t.mute
#define C_WARN g_t.warn
#define C_FIELD g_t.field
#ifdef MASTER
#define APPNAME L"Overfield Master"
#define APPNAME_A "Overfield Master"
#else
#define APPNAME L"Overfield Server"
#define APPNAME_A "Overfield Server"
#endif
#define WM_DATA (WM_APP + 1)
#define WM_TRAY (WM_APP + 2)
#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER 0x1501
#endif

static HWND g_win, g_list, g_logv, g_find, g_search;
static HFONT f_title, f_h, f_body, f_small, f_btn, f_mono, f_icon;
static HBRUSH br_panel, br_field;
static char g_dir[MAX_PATH], g_token[64];
static int g_port = 18881;
static HANDLE g_proc;                 /* the server we started (NULL if attached to one started elsewhere) */
static void show_start_errors(void);
static volatile int g_up, g_starting;
static int g_hover, g_filter, g_sel = -1;
static long g_lognext;
static int g_follow = 1;   /* next log rebuild jumps to the newest line (filter change, start) */
/* where the server is: this PC (g_remote 0, token) or another device (g_host, signing key from the admin password) */
static char g_host[256]; static int g_remote; static unsigned char g_key[32]; static int g_haskey;
static NOTIFYICONDATAW g_tray; static int g_bg; static DWORD g_http_timeout = 20000;

/* ---------------------------------------------------------------- players */
struct pl { int pid; char uid[64]; wchar_t name[64]; int level, online, banned, muted, pw, official, label; };
static struct pl g_pl[2000], g_pl_new[2000]; static int g_npl, g_npl_new;
static CRITICAL_SECTION g_cs;

/* ---------------------------------------------------------------- log */
#define LOGMAX 3000
static wchar_t *g_lines[LOGMAX]; static int g_nlines, g_lines_dirty;

static void add_line(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = (wchar_t *)malloc(n * sizeof(wchar_t)); MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    EnterCriticalSection(&g_cs);
    if (g_nlines == LOGMAX) { free(g_lines[0]); memmove(g_lines, g_lines + 1, (LOGMAX - 1) * sizeof *g_lines); g_nlines--; }
    g_lines[g_nlines++] = w; g_lines_dirty = 1;
    LeaveCriticalSection(&g_cs);
}
static void note(const wchar_t *fmt, ...) {
    wchar_t b[600]; va_list ap; va_start(ap, fmt); vswprintf(b, 600, fmt, ap); va_end(ap);
    char u[1800]; SYSTEMTIME t; GetLocalTime(&t);
    char m[1700]; WideCharToMultiByte(CP_UTF8, 0, b, -1, m, sizeof m, NULL, NULL);
    snprintf(u, sizeof u, "%02d:%02d:%02d [panel] %s", t.wHour, t.wMinute, t.wSecond, m);
    add_line(u);
}

/* ---------------------------------------------------------------- signing (another device) */
static int hmac256(const unsigned char *key, int kl, const unsigned char *msg, int ml, unsigned char out[32]) {
    BCRYPT_ALG_HANDLE alg; BCRYPT_HASH_HANDLE hh; int ok = 0;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, key ? BCRYPT_ALG_HANDLE_HMAC_FLAG : 0)) return 0;
    if (!BCryptCreateHash(alg, &hh, NULL, 0, (PUCHAR)key, key ? kl : 0, 0)) {
        ok = !BCryptHashData(hh, (PUCHAR)msg, ml, 0) && !BCryptFinishHash(hh, out, 32, 0);
        BCryptDestroyHash(hh);
    }
    BCryptCloseAlgorithmProvider(alg, 0); return ok;
}
static void hexs(const unsigned char *b, int n, char *o) { for (int i = 0; i < n; i++) sprintf(o + 2 * i, "%02x", b[i]); o[2 * n] = 0; }
static int unhex(const char *h, unsigned char *o, int n) {
    for (int i = 0; i < n; i++) { unsigned v; if (sscanf(h + 2 * i, "%2x", &v) != 1) return 0; o[i] = (unsigned char)v; } return 1;
}
static int derive_key(const char *pw, const char *salthex, int rounds, unsigned char out[32]) {
    unsigned char salt[64]; int sl = (int)strlen(salthex) / 2; if (sl > 64 || !unhex(salthex, salt, sl)) return 0;
    BCRYPT_ALG_HANDLE alg; if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, BCRYPT_ALG_HANDLE_HMAC_FLAG)) return 0;
    int ok = !BCryptDeriveKeyPBKDF2(alg, (PUCHAR)pw, (ULONG)strlen(pw), salt, sl, rounds, out, 32, 0);
    BCryptCloseAlgorithmProvider(alg, 0); return ok;
}
static void conn_ini(char *p) {
    snprintf(p, MAX_PATH, "%s" APPNAME_A ".ini", g_dir);
    if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) { char old[MAX_PATH]; snprintf(old, MAX_PATH, "%sRozefield Server.ini", g_dir); MoveFileA(old, p); }
}
static void load_conn(void) {
    char p[MAX_PATH], k[80]; conn_ini(p);
    GetPrivateProfileStringA("connect", "host", "", g_host, sizeof g_host, p);
    GetPrivateProfileStringA("connect", "key", "", k, sizeof k, p);
    g_remote = g_host[0] != 0; g_haskey = strlen(k) == 64 && unhex(k, g_key, 32);
}
static void save_conn(void) {
    char p[MAX_PATH], k[80] = ""; conn_ini(p); if (g_haskey) hexs(g_key, 32, k);
    WritePrivateProfileStringA("connect", "host", g_host, p); WritePrivateProfileStringA("connect", "key", g_remote ? k : "", p);
}

/* ---------------------------------------------------------------- HTTP to the server */
/* one admin call to any Overfield Server: remote = signed with key, else this PC's token */
static int http_at(const char *host, int remote, const unsigned char *key, DWORD timeout,
                   const char *method, const char *path, const char *body, int blen, char **out, int *outlen) {
    *out = NULL; if (outlen) *outlen = 0;
    struct addrinfo hints = {0}, *ai = NULL; hints.ai_family = AF_INET; hints.ai_socktype = SOCK_STREAM;
    /* host may carry a port (a playit.gg address: name:port, which reaches the server's link port) */
    char port[16], hn[256]; snprintf(port, sizeof port, "%d", g_port); snprintf(hn, sizeof hn, "%s", remote ? host : "127.0.0.1");
    { char *c = strrchr(hn, ':'); if (c && atoi(c + 1) > 0) { snprintf(port, sizeof port, "%d", atoi(c + 1)); *c = 0; } }
    /* this PC: the link port first (the game's Rozefield link may hold 18881 when the game started first) */
    if (!remote) snprintf(port, sizeof port, "18880");
    if (getaddrinfo(hn, port, &hints, &ai) != 0 || !ai) return 0;
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    DWORD to = timeout; setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (char *)&to, sizeof to); setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&to, sizeof to);
    int c = connect(s, ai->ai_addr, (int)ai->ai_addrlen); freeaddrinfo(ai);
    if (c != 0 && !remote) {   /* an older server without the link port */
        closesocket(s); snprintf(port, sizeof port, "%d", g_port); ai = NULL;
        if (getaddrinfo(hn, port, &hints, &ai) != 0 || !ai) return 0;
        s = socket(AF_INET, SOCK_STREAM, 0); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (char *)&to, sizeof to); setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&to, sizeof to);
        c = connect(s, ai->ai_addr, (int)ai->ai_addrlen); freeaddrinfo(ai);
    }
    if (c != 0) { closesocket(s); return 0; }
    char hdr[700], auth[300] = "";
    if (remote) {
        unsigned char bh[32], sig[32]; char bhx[65], sigx[65]; hmac256(NULL, 0, (const unsigned char *)body, blen, bh); hexs(bh, 32, bhx);
        long long t = (long long)time(NULL); size_t ml = strlen(path) + 200; char *msg = (char *)malloc(ml);
        int n = snprintf(msg, ml, "%lld\n%s\n%s\n%s", t, method, path, bhx);
        hmac256(key, 32, (const unsigned char *)msg, n, sig); hexs(sig, 32, sigx); free(msg);
        snprintf(auth, sizeof auth, "X-Admin-Time: %lld\r\nX-Admin-Sig: %s\r\n", t, sigx);
    } else snprintf(auth, sizeof auth, "X-Admin-Token: %s\r\n", g_token);
    int hl = snprintf(hdr, sizeof hdr, "%s %s HTTP/1.0\r\nHost: rozefield\r\n%sContent-Length: %d\r\n\r\n", method, path, auth, blen);
    send(s, hdr, hl, 0);
    for (int off = 0; off < blen;) { int n = send(s, body + off, blen - off, 0); if (n <= 0) break; off += n; }
    int cap = 65536, len = 0, r; char *b = (char *)malloc(cap + 1);
    while ((r = recv(s, b + len, cap - len, 0)) > 0) { len += r; if (len == cap) { cap *= 2; b = (char *)realloc(b, cap + 1); } }
    b[len] = 0; closesocket(s);
    int code = 0; sscanf(b, "HTTP/%*s %d", &code);
    char *p = strstr(b, "\r\n\r\n");
    if (!p || code != 200) { free(b); return code == 403 ? -1 : 0; }
    int bl = len - (int)(p + 4 - b);
    memmove(b, p + 4, bl + 1);
    *out = b; if (outlen) *outlen = bl; return 1;
}
static int http_raw(const char *method, const char *path, const char *body, int blen, char **out, int *outlen) {
    return http_at(g_host, g_remote, g_key, g_http_timeout, method, path, body, blen, out, outlen);
}
static int http(const char *method, const char *path, const char *body, int blen, char **out) {
    return http_raw(method, path, body, blen, out, NULL) == 1;
}
static wchar_t *wide(const char *u) {
    int n = MultiByteToWideChar(CP_UTF8, 0, u, -1, NULL, 0); wchar_t *w = (wchar_t *)malloc(n * sizeof(wchar_t));
    MultiByteToWideChar(CP_UTF8, 0, u, -1, w, n); return w;
}
/* POST/GET a hosting call; returns malloc'd text after OK| / ERR| (or the whole answer), *ok set */
static wchar_t *host_call(const char *method, const char *path, const char *body, int blen, int *ok) {
    char *out; *ok = 0;
    if (!http(method, path, body, blen, &out)) return _wcsdup(L"The server didn't answer (or refused the admin password).");
    *ok = strncmp(out, "ERR|", 4) != 0;
    const char *t = (!strncmp(out, "OK|", 3) || !strncmp(out, "ERR|", 4)) ? strchr(out, '|') + 1 : out;
    wchar_t *w = wide(t); free(out); return w;
}

static void read_token(void) {
    char p[MAX_PATH]; snprintf(p, sizeof p, "%ssave\\admin_token.txt", g_dir);
    FILE *f = fopen(p, "rb"); g_token[0] = 0;
    if (f) { size_t n = fread(g_token, 1, sizeof g_token - 1, f); g_token[n] = 0; fclose(f); }
    for (char *c = g_token; *c; c++) if (*c == '\r' || *c == '\n') { *c = 0; break; }
}

/* send an action; returns malloc'd UTF-16 result text (after OK| / ERR|), *ok set */
static wchar_t *act(const char *body, int *ok) {
    char *out; *ok = 0;
    if (!http("POST", "/admin/do", body, (int)strlen(body), &out)) {
        wchar_t *w = _wcsdup(L"The server didn't answer. Is it running?"); return w;
    }
    *ok = strncmp(out, "OK|", 3) == 0;
    char *t = strchr(out, '|'); t = t ? t + 1 : out;
    int n = MultiByteToWideChar(CP_UTF8, 0, t, -1, NULL, 0);
    wchar_t *w = (wchar_t *)malloc(n * sizeof(wchar_t)); MultiByteToWideChar(CP_UTF8, 0, t, -1, w, n);
    free(out); return w;
}

/* escape a field value for the key=value body */
static void put_kv(char *b, size_t bs, const char *k, const wchar_t *v) {
    char u[4096]; WideCharToMultiByte(CP_UTF8, 0, v, -1, u, sizeof u, NULL, NULL);
    size_t l = strlen(b); l += snprintf(b + l, bs - l, "\n%s=", k);
    for (char *c = u; *c && l < bs - 3; c++) {
        if (*c == '\r') continue;
        if (*c == '\n') { b[l++] = '\\'; b[l++] = 'n'; } else b[l++] = *c;
    }
    b[l] = 0;
}

/* ---------------------------------------------------------------- server process */
/* traffic (GET /admin/host/traffic): rates, 60 x 10 s history, per player */
static long long t_down, t_up, t_msgs, t_today, t_dl;
static int t_hist[60][3], t_nhist;
struct tp { wchar_t name[64]; long long down, up, msgs; };
static struct tp t_pl[12]; static int t_npl;
static void parse_traffic(char *out) {
    char *save = NULL; int np = 0;
    for (char *line = strtok_s(out, "\n", &save); line; line = strtok_s(NULL, "\n", &save)) {
        if (!strncmp(line, "rate|", 5)) sscanf(line + 5, "%lld|%lld|%lld|%lld|%lld", &t_down, &t_up, &t_msgs, &t_today, &t_dl);
        else if (!strncmp(line, "hist|", 5)) {
            int n = 0; char *q = line + 5;
            while (*q && n < 60) { sscanf(q, "%d,%d,%d", &t_hist[n][0], &t_hist[n][1], &t_hist[n][2]); n++; q = strchr(q, ';'); if (!q) break; q++; }
            t_nhist = n;
        } else if (!strncmp(line, "p|", 2) && np < 12) {
            char *f[5] = {0}; int k = 0; char *q = line;
            while (k < 5) { f[k++] = q; char *bar = strchr(q, '|'); if (!bar) break; *bar = 0; q = bar + 1; }
            if (k == 5) { MultiByteToWideChar(CP_UTF8, 0, f[1], -1, t_pl[np].name, 64); t_pl[np].down = atoll(f[2]); t_pl[np].up = atoll(f[3]); t_pl[np].msgs = atoll(f[4]); np++; }
        }
    }
    t_npl = np;
}

static DWORD WINAPI poller(LPVOID a) {
    for (int tick = 0;; tick++) {
        char *out;
        if (!g_remote && (g_token[0] == 0 || tick % 10 == 0)) read_token();
        int up = (g_remote ? g_haskey : g_token[0] != 0) && http("GET", "/admin/players", "", 0, &out);
        if (up) {
            g_npl_new = 0;
            char *save = NULL;
            for (char *line = strtok_s(out, "\n", &save); line && g_npl_new < 2000; line = strtok_s(NULL, "\n", &save)) {
                struct pl *p = &g_pl_new[g_npl_new]; char nm[200] = "";
                char *f[10] = {0}; int k = 0; char *q = line;
                while (k < 10) { f[k++] = q; char *bar = strchr(q, '|'); if (!bar) break; *bar = 0; q = bar + 1; }
                if (k < 10) continue;
                p->pid = atoi(f[0]); snprintf(p->uid, sizeof p->uid, "%s", f[1]); snprintf(nm, sizeof nm, "%s", f[2]);
                MultiByteToWideChar(CP_UTF8, 0, nm, -1, p->name, 64);
                p->level = atoi(f[3]); p->online = atoi(f[4]); p->banned = atoi(f[5]); p->muted = atoi(f[6]); p->pw = atoi(f[7]);
                p->official = atoi(f[8]); p->label = atoi(f[9]);
                g_npl_new++;
            }
            free(out);
            char path[64]; snprintf(path, sizeof path, "/admin/log?since=%ld", g_lognext);
            if (http("GET", path, "", 0, &out)) {
                char *nl = strchr(out, '\n');
                long next = atol(out);
                if (nl && next > g_lognext) {
                    char *save2 = NULL;
                    for (char *l = strtok_s(nl + 1, "\n", &save2); l; l = strtok_s(NULL, "\n", &save2)) {
                        add_line(l);
                        /* built-in playit.gg asks the host to sign in once: open that page on this PC */
                        const char *u = strstr(l, "https://playit.gg/claim/");
                        static char opened[96];
                        if (u && strstr(l, "sign-in") && strncmp(opened, u, sizeof opened - 1)) {
                            snprintf(opened, sizeof opened, "%.95s", u);
                            if (!g_remote) ShellExecuteA(NULL, "open", opened, NULL, NULL, SW_SHOWNORMAL);
                            note(g_remote ? L"playit.gg: open %hs on any device and sign in once (free), so players anywhere can join."
                                          : L"playit.gg: sign in once on the page that opened (free) - then players anywhere can join.", opened);
                        }
                    }
                }
                g_lognext = next;
                free(out);
            }
            if (tick % 2 == 0 && http("GET", "/admin/host/traffic", "", 0, &out)) { parse_traffic(out); free(out); }
            PostMessageW(g_win, WM_DATA, 1, 0);
        } else PostMessageW(g_win, WM_DATA, 0, 0);
        g_up = up;
        if (g_proc && WaitForSingleObject(g_proc, 0) == WAIT_OBJECT_0) {
            DWORD code = 0; GetExitCodeProcess(g_proc, &code); CloseHandle(g_proc); g_proc = NULL;
            note(L"The server stopped (exit code %lu).", code);
            if (code) show_start_errors();
        }
        Sleep(up ? 700 : 1200);
    }
    return 0;
}

static HANDLE open_startlog(int fresh) {  /* start_errors.log next to the server: pip + Python output, for the panel to show */
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE}; char p[MAX_PATH]; snprintf(p, sizeof p, "%sstart_errors.log", g_dir);
    HANDLE h = CreateFileA(p, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, fresh ? CREATE_ALWAYS : OPEN_ALWAYS, 0, NULL);
    return h == INVALID_HANDLE_VALUE ? NULL : h;
}
static int run_logged(const wchar_t *cmd, int logit, DWORD wait) {   /* runs a command hidden; 1 if exit code 0 */
    STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; wchar_t c[1024]; wcsncpy(c, cmd, 1023); c[1023] = 0;
    wchar_t wd[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, g_dir, -1, wd, MAX_PATH);
    HANDLE lg = logit ? open_startlog(0) : NULL;
    if (lg) { si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = lg; si.hStdError = lg; si.hStdInput = NULL;
              char hdr[1200]; int n = snprintf(hdr, sizeof hdr, "\r\n> %ls\r\n", cmd); DWORD w; WriteFile(lg, hdr, n, &w, NULL); }
    BOOL ok = CreateProcessW(NULL, c, NULL, NULL, lg != NULL, CREATE_NO_WINDOW, NULL, wd, &si, &pi);
    if (lg) CloseHandle(lg);
    if (!ok) return 0;
    WaitForSingleObject(pi.hProcess, wait); DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread); return code == 0;
}
static int run_ok(const wchar_t *cmd) { return run_logged(cmd, 0, 120000); }

static void show_start_errors(void) {   /* the last lines of start_errors.log that explain a failed start */
    char p[MAX_PATH]; snprintf(p, sizeof p, "%sstart_errors.log", g_dir);
    FILE *f = fopen(p, "rb"); if (!f) return;
    static char buf[65536]; fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, sz > 65000 ? sz - 65000 : 0, SEEK_SET);
    size_t n = fread(buf, 1, sizeof buf - 1, f); fclose(f); buf[n] = 0;
    char *lines[8]; int cnt = 0; char *e = buf + n;
    while (e > buf && cnt < 8) {   /* walk back over the last non-empty lines */
        while (e > buf && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ')) *--e = 0;
        char *b = e; while (b > buf && b[-1] != '\n') b--;
        if (b == e) break; lines[cnt++] = b; e = b;
    }
    if (!cnt) return;
    note(L"Why it stopped (from start_errors.log in the Server folder):");
    for (int i = cnt - 1; i >= 0; i--) { wchar_t w[400]; MultiByteToWideChar(CP_UTF8, 0, lines[i], -1, w, 400); w[399] = 0; note(L"    %ls", w); }
}

/* Windows Firewall rule for the server ports, once per PC (Windows asks Yes once). 2 = already done, 1 = done now, 0 = declined */
static int firewall_open(HWND owner) {
    char p[MAX_PATH]; conn_ini(p);
    if (GetPrivateProfileIntA("setup", "firewall", 0, p) >= 2) return 2;   /* 2 = includes the link port 18880 */
    SHELLEXECUTEINFOW se = {sizeof se}; se.fMask = SEE_MASK_NOCLOSEPROCESS; se.hwnd = owner; se.lpVerb = L"runas"; se.lpFile = L"cmd.exe"; se.nShow = SW_HIDE;
    se.lpParameters = L"/c netsh advfirewall firewall delete rule name=Rozefield >nul & netsh advfirewall firewall add rule name=Rozefield dir=in action=allow protocol=TCP localport=18880,80,18881,11001";
    DWORD code = 1;
    if (ShellExecuteExW(&se) && se.hProcess) { WaitForSingleObject(se.hProcess, 20000); GetExitCodeProcess(se.hProcess, &code); CloseHandle(se.hProcess); }
    if (code == 0) { WritePrivateProfileStringA("setup", "firewall", "2", p); return 1; }
    return 0;
}
static DWORD WINAPI start_thread(LPVOID a) {
    if (g_up) { note(L"The server is already running."); g_starting = 0; return 0; }
    if (g_proc && WaitForSingleObject(g_proc, 0) == WAIT_TIMEOUT) { note(L"The server is still starting - give it a moment."); g_starting = 0; return 0; }
    if (!g_remote) {   /* a server left running from an earlier start (not answering this panel): stop it first */
        char pp[MAX_PATH]; snprintf(pp, sizeof pp, "%ssave\\server.pid", g_dir);
        FILE *pf = fopen(pp, "rb"); DWORD pid = 0;
        if (pf) { if (fscanf(pf, "%lu", &pid) != 1) pid = 0; fclose(pf); }
        if (pid) {
            HANDLE old = OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid);
            if (old) {
                wchar_t img[MAX_PATH] = L""; DWORD n = MAX_PATH; QueryFullProcessImageNameW(old, 0, img, &n);
                const wchar_t *b = wcsrchr(img, L'\\'); b = b ? b + 1 : img;
                if (!_wcsnicmp(b, L"python", 6) || !_wcsnicmp(b, L"py.exe", 6)) {
                    note(L"Stopping a server left running from an earlier start...");
                    TerminateProcess(old, 0); WaitForSingleObject(old, 5000);
                }
                CloseHandle(old);
            }
        }
        /* an older copy that wrote no pid file (or was started by hand): find it by its command line, ask before stopping it */
        static const wchar_t *find = L"powershell -NoProfile -NonInteractive -Command \"if (@(Get-CimInstance Win32_Process -Filter \\\"Name like 'py%'\\\" | ? { $_.CommandLine -like '*rozefield_server.py*' }).Count) { exit 1 }\"";
        static const wchar_t *stop = L"powershell -NoProfile -NonInteractive -Command \"Get-CimInstance Win32_Process -Filter \\\"Name like 'py%'\\\" | ? { $_.CommandLine -like '*rozefield_server.py*' } | % { Stop-Process -Id $_.ProcessId -Force }\"";
        if (!run_ok(find)) {
            if (MessageBoxW(g_win, L"Another Overfield Server is still running in the background (an older copy). It holds the ports, so this one can't start.\n\nStop the old one now? Players on it will be disconnected.",
                            APPNAME, MB_YESNO | MB_ICONQUESTION) != IDYES) {
                note(L"Not started: an older server is still running. Close it (or press Start again and choose Yes)."); g_starting = 0; return 0;
            }
            note(L"Stopping the older server...");
            run_ok(stop); Sleep(1500);
        }
    }
    note(L"Starting the server...");
    if (!g_remote) { int fw = firewall_open(g_win);
        if (fw == 1) note(L"Windows Firewall now lets players in (TCP 18880).");
        else if (fw == 0) note(L"Windows Firewall wasn't changed (the Yes prompt was declined): players on other PCs can't connect until you allow it (Setup)."); }
    /* same choice of Python as start_server.bat: an installed 3.13 / 3.12, else py -3, else python */
    static wchar_t own[MAX_PATH + 4]; static const wchar_t *pys[] = {own, L"py -3.13", L"py -3.12", L"py -3", L"python"};
    { wchar_t wd0[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, g_dir, -1, wd0, MAX_PATH); swprintf(own, MAX_PATH + 4, L"\"%lspython\\python.exe\"", wd0); }
    const wchar_t *py = NULL;
    for (int i = 0; i < 5 && !py; i++) { wchar_t c[64]; swprintf(c, 64, L"%ls -c \"1\"", pys[i]); if (run_ok(c)) py = pys[i]; }
    if (!py) { note(L"Python 3 was not found. Run setup_python.bat once (or install Python from python.org)."); g_starting = 0; return 0; }
    wchar_t c[256]; swprintf(c, 256, L"%ls -c \"import google.protobuf, cramjam\"", py);
    { HANDLE lg = open_startlog(1); if (lg) CloseHandle(lg); }   /* fresh log for this start */
    if (!run_ok(c)) {
        note(L"Installing what the server needs (first start, needs internet)...");
        static const wchar_t *need[] = {L"protobuf>=4.25", L"cramjam>=2.8", L"dpkt>=1.9"};
        for (int i = 0; i < 3; i++) {
            swprintf(c, 256, L"%ls -m pip install --disable-pip-version-check \"%ls\"", py, need[i]);
            if (!run_logged(c, 1, 600000)) {
                note(L"Could not install %ls.", need[i]);
                swprintf(c, 256, L"%ls -c \"import sys; sys.exit(sys.version_info >= (3, 14))\"", py);
                if (!run_ok(c)) note(L"This Python is newer than the server supports. Run setup_python.bat once in the Server folder (it gets Python 3.12 just for the server), then press Start again.");
                else note(L"Check the internet connection, then press Start again.");
                show_start_errors(); g_starting = 0; return 0;
            }
        }
        note(L"Done.");
    }
    char game[MAX_PATH], gp[MAX_PATH]; snprintf(game, sizeof game, "%s..\\Overfield", g_dir); snprintf(gp, sizeof gp, "%sgame_path.txt", g_dir);
    FILE *f = fopen(gp, "rb"); if (f) { if (fgets(game, sizeof game, f)) { char *e = game + strlen(game); while (e > game && (e[-1] == '\r' || e[-1] == '\n' || e[-1] == ' ')) *--e = 0; } fclose(f); }
    wchar_t wgame[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, game, -1, wgame, MAX_PATH);
    wchar_t cmd[1024]; swprintf(cmd, 1024, L"%ls rozefield_server.py --res-dir \"%ls\\launcher_Data\\yoo\"", py, wgame);
    STARTUPINFOW si = {sizeof si}; si.dwFlags = STARTF_USESTDHANDLES;
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
    HANDLE lg = open_startlog(0); if (!lg) lg = nul;
    si.hStdInput = nul; si.hStdOutput = lg; si.hStdError = lg;
    PROCESS_INFORMATION pi; wchar_t wd[MAX_PATH]; MultiByteToWideChar(CP_ACP, 0, g_dir, -1, wd, MAX_PATH);
    if (!CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, wd, &si, &pi)) { note(L"Could not start Python."); CloseHandle(nul); if (lg != nul) CloseHandle(lg); g_starting = 0; return 0; }
    CloseHandle(nul); if (lg != nul) CloseHandle(lg); CloseHandle(pi.hThread); g_proc = pi.hProcess; g_lognext = 0;
    for (int i = 0; i < 60 && !g_up && g_proc; i++) Sleep(500);
    if (g_up) note(L"Server is up.");
    else if (g_proc) note(L"The server is still starting (the first start builds the game data, a minute or two)...");
    g_starting = 0;
    return 0;
}
static void start_server(void) {
    if (g_remote) { note(L"Connected to %hs: start it on that device (or it starts by itself as a service).", g_host); return; }
    if (!g_starting) { g_starting = 1; CloseHandle(CreateThread(NULL, 0, start_thread, NULL, 0, NULL)); }
}
static void stop_server(void) {
    int ok; wchar_t *r = act("stop", &ok); free(r);
    if (g_proc) { if (WaitForSingleObject(g_proc, 4000) != WAIT_OBJECT_0) TerminateProcess(g_proc, 0); }
    note(L"Server stopped.");
}
static DWORD WINAPI restart_thread(LPVOID a) {
    if (g_remote) { int ok; wchar_t *r = host_call("POST", "/admin/host/restart", "", 0, &ok); note(L"Restart: %ls", r); free(r); return 0; }
    stop_server(); for (int i = 0; i < 20 && g_up; i++) Sleep(300); Sleep(800); start_server(); return 0;
}

/* ---------------------------------------------------------------- dialogs */
static wchar_t g_dlg_out[10][1024]; static int g_dlg_done, g_dlg_n;
static HWND g_dlg_edits[10], g_dlg_combo;

static LRESULT CALLBACK DlgProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: SetTextColor((HDC)w, C_TXT); SetBkColor((HDC)w, C_FIELD); return (LRESULT)br_field;
    case WM_CTLCOLORSTATIC: SetTextColor((HDC)w, C_MUTE); SetBkColor((HDC)w, C_PANEL); return (LRESULT)br_panel;
    case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); FillRect((HDC)w, &r, br_panel); return 1; }
    case WM_COMMAND:
        if (LOWORD(w) == IDOK) { for (int i = 0; i < g_dlg_n; i++) GetWindowTextW(g_dlg_edits[i], g_dlg_out[i], 1024); g_dlg_done = 1; DestroyWindow(h); return 0; }
        if (LOWORD(w) == IDCANCEL) { g_dlg_done = -1; DestroyWindow(h); return 0; }
        break;
    case WM_CLOSE: g_dlg_done = -1; DestroyWindow(h); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

/* fields: label, initial text; flags bit0 = password, bit1 = multiline (last field only). Returns 1 on OK. */
static int ask(const wchar_t *title, const wchar_t *intro, int n, const wchar_t **labels, const wchar_t **init, int flags) {
    int W = (flags & 4) ? 620 : 460, rowh = n > 5 ? 52 : 58, H = 120 + n * rowh + ((flags & 2) ? 90 : 0) + (intro ? 44 : 0);
    RECT pr; GetWindowRect(g_win, &pr);
    HWND d = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"RzDlg", title, WS_POPUP | WS_CAPTION | WS_SYSMENU,
                             (pr.left + pr.right - W) / 2, max(0, (int)(pr.top + pr.bottom - H) / 2), W, H, g_win, NULL, GetModuleHandleW(NULL), NULL);
    int y = 16;
    if (intro) { HWND s = CreateWindowW(L"STATIC", intro, WS_CHILD | WS_VISIBLE, 18, y, W - 40, 40, d, NULL, NULL, NULL); SendMessageW(s, WM_SETFONT, (WPARAM)f_small, TRUE); y += 44; }
    g_dlg_n = n;
    for (int i = 0; i < n; i++) {
        HWND s = CreateWindowW(L"STATIC", labels[i], WS_CHILD | WS_VISIBLE, 18, y, W - 40, 18, d, NULL, NULL, NULL);
        SendMessageW(s, WM_SETFONT, (WPARAM)f_small, TRUE);
        int multi = (flags & 2) && i == n - 1;
        int pw = (flags & 1) || ((flags >> 8) & (1 << i));   /* bit 8+i: only field i hides what is typed */
        DWORD st = WS_CHILD | WS_VISIBLE | WS_TABSTOP | (multi ? (ES_MULTILINE | ES_WANTRETURN | WS_VSCROLL) : ES_AUTOHSCROLL) | (pw ? ES_PASSWORD : 0);
        g_dlg_edits[i] = CreateWindowExW(0, L"EDIT", init && init[i] ? init[i] : L"", st, 18, y + 20, W - 40, multi ? 110 : 28, d, NULL, NULL, NULL);
        SendMessageW(g_dlg_edits[i], WM_SETFONT, (WPARAM)f_body, TRUE);
        SendMessageW(g_dlg_edits[i], EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELONG(6, 6));
        y += rowh + (multi ? 90 : 0);
    }
    HWND ok = CreateWindowW(L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, W - 220, y + 4, 92, 32, d, (HMENU)IDOK, NULL, NULL);
    HWND ca = CreateWindowW(L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | WS_TABSTOP, W - 120, y + 4, 92, 32, d, (HMENU)IDCANCEL, NULL, NULL);
    SendMessageW(ok, WM_SETFONT, (WPARAM)f_body, TRUE); SendMessageW(ca, WM_SETFONT, (WPARAM)f_body, TRUE);
    ShowWindow(d, SW_SHOW); EnableWindow(g_win, FALSE); if (n) SetFocus(g_dlg_edits[0]);
    g_dlg_done = 0; MSG msg;
    while (!g_dlg_done) {
        BOOL r = GetMessageW(&msg, NULL, 0, 0);
        if (r <= 0) { if (r == 0) PostQuitMessage((int)msg.wParam); break; }   /* hand the quit on to the main loop */
        if (!IsDialogMessageW(d, &msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    EnableWindow(g_win, TRUE); SetForegroundWindow(g_win);
    return g_dlg_done == 1;
}

static void show_text(const wchar_t *title, const wchar_t *text) {   /* long results (chat log) */
    const wchar_t *lab[] = {L""}; const wchar_t *init[] = {text};
    ask(title, NULL, 1, lab, init, 2);
}

/* ---------------------------------------------------------------- actions */
enum { B_NONE, B_CLOSE, B_MIN, B_START, B_STOP, B_RESTART, B_SAVEDIR, B_LOGFILE, B_IMPORT, B_MAILALL,
       B_CONNECT, B_HOSTING, B_IMPORTS, B_MOVE, B_PACKAGE, B_SHARE, B_SETUP, B_PUSH, B_DELETED, B_MASTER, B_MAX, B_THEME, B_BUGS,
       A_FIRST, A_RESETPW = A_FIRST, A_CLEARPW, A_RENAME, A_GM, A_MAIL, A_CHAT, A_KICK, A_BAN, A_MUTE, A_RECLAIM, A_ASSIGN, A_DELETE, A_LAST,
       F_FIRST = 50 };
static const wchar_t *ACT_LABEL[] = {L"Reset password", L"Clear password", L"Rename", L"GM commands", L"Send mail", L"Chat log",
                                     L"Kick", L"Ban", L"Mute", L"Reclaim old ID", L"Assign ID", L"Delete player"};
static const wchar_t *FILTERS[] = {L"All", L"Logins", L"Errors", L"Bugs", L"Chat", L"Admin", L"HTTP", L"Player"};
#define NFILT 8
#define F_PLAYER 7
/* Main window layout: worked out from the window size on every resize (layout()); clicks go to hot zones. */
static RECT r_close, r_min, r_max, r_theme, r_start, r_stop, r_restart, r_import, r_mailall, r_connect, r_deleted;
static RECT r_act[12], r_filt[NFILT];
struct hz { RECT r; int id; }; static struct hz g_hz[64]; static int g_nhz;

static struct pl *sel(void) { return (g_sel >= 0 && g_sel < g_npl) ? &g_pl[g_sel] : NULL; }

static void result(const wchar_t *what, wchar_t *r, int ok) {
    if (wcslen(r) > 160 || wcschr(r, L'\n')) show_text(what, r);
    else MessageBoxW(g_win, r, what, MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONWARNING));
    free(r);
}

/* ---------------------------------------------------------------- hosting */
/* value of "key" in a flat JSON text (after `from`): strings (with \" and \\), true/false/numbers */
static int json_get(const char *js, const char *from, const char *key, char *out, int n) {
    out[0] = 0; const char *b = from ? strstr(js, from) : js; if (!b) return 0;
    char k[80]; snprintf(k, sizeof k, "\"%s\":", key); const char *p = strstr(b, k); if (!p) return 0;
    p += strlen(k); while (*p == ' ') p++;
    int i = 0;
    if (*p == '"') { for (p++; *p && *p != '"' && i < n - 1; p++) { if (*p == '\\' && p[1]) { p++; out[i++] = *p == 'n' ? '\n' : *p; } else out[i++] = *p; } }
    else while (*p && *p != ',' && *p != '}' && i < n - 1) out[i++] = *p++;
    out[i] = 0; return 1;
}
static void json_put(char *b, size_t bs, const char *k, const wchar_t *v, int boolean) {
    char u[2048]; WideCharToMultiByte(CP_UTF8, 0, v, -1, u, sizeof u, NULL, NULL);
    size_t l = strlen(b); l += snprintf(b + l, bs - l, "%s\"%s\":", l > 1 ? "," : "", k);
    if (boolean) { snprintf(b + l, bs - l, "%s", (u[0] == 'y' || u[0] == 'Y' || u[0] == '1' || u[0] == 'o' || u[0] == 'O') ? "true" : "false"); return; }
    b[l++] = '"';
    for (char *c = u; *c && l < bs - 4; c++) { if (*c == '"' || *c == '\\') b[l++] = '\\'; if ((unsigned char)*c >= 32) b[l++] = *c; }
    b[l++] = '"'; b[l] = 0;
}
#define RUNKEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
static int autostart_on(void) {
    wchar_t v[MAX_PATH * 2]; DWORD sz = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, RUNKEY, APPNAME, RRF_RT_REG_SZ, NULL, v, &sz) == ERROR_SUCCESS) return 1;
    sz = sizeof v; return RegGetValueW(HKEY_CURRENT_USER, RUNKEY, L"Rozefield Server", RRF_RT_REG_SZ, NULL, v, &sz) == ERROR_SUCCESS;
}
static void autostart_set(int on) {
    HKEY k; if (RegCreateKeyExW(HKEY_CURRENT_USER, RUNKEY, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL)) return;
    if (on) { wchar_t exe[MAX_PATH], v[MAX_PATH + 32]; GetModuleFileNameW(NULL, exe, MAX_PATH); swprintf(v, MAX_PATH + 32, L"\"%ls\" --background", exe);
              RegSetValueExW(k, APPNAME, 0, REG_SZ, (BYTE *)v, (DWORD)((wcslen(v) + 1) * sizeof(wchar_t))); }
    else RegDeleteValueW(k, APPNAME);
    RegDeleteValueW(k, L"Rozefield Server");   /* the name before the rename */
    RegCloseKey(k);
}

static void do_connect(void) {
    wchar_t host[256]; MultiByteToWideChar(CP_UTF8, 0, g_host, -1, host, 256);
    const wchar_t *lab[] = {L"Server address: its name, internet or home-network address, or its playit.gg address (leave empty for this PC)"}; const wchar_t *init[] = {host};
    if (!ask(L"Connect", L"Control the Overfield Server on another device (mini PC, Linux box, VPS) with its admin password.", 1, lab, init, 4)) return;
    char nh[256]; WideCharToMultiByte(CP_UTF8, 0, g_dlg_out[0], -1, nh, sizeof nh, NULL, NULL);
    { char *e = nh + strlen(nh); while (e > nh && (e[-1] == ' ' || e[-1] == '/')) *--e = 0; char *b = nh; while (*b == ' ') b++;
      if (!strncmp(b, "http://", 7)) b += 7; memmove(nh, b, strlen(b) + 1); }   /* name:port is kept (playit.gg address) */
    if (!nh[0] || !strcmp(nh, "localhost") || !strcmp(nh, "127.0.0.1")) {
        g_host[0] = 0; g_remote = 0; g_haskey = 0; save_conn(); read_token(); note(L"Connected to this PC."); return;
    }
    const wchar_t *lab2[] = {L"Admin password (set on that device)"};
    if (!ask(L"Connect", NULL, 1, lab2, NULL, 1)) return;
    char pw[512]; WideCharToMultiByte(CP_UTF8, 0, g_dlg_out[0], -1, pw, sizeof pw, NULL, NULL);
    char old[256]; int oldr = g_remote, oldk = g_haskey; unsigned char oldkey[32]; strcpy(old, g_host); memcpy(oldkey, g_key, 32);
    strcpy(g_host, nh); g_remote = 1; g_haskey = 0;
    char *out; int ok = 0;
    if (http("GET", "/admin/salt", "", 0, &out)) {
        char *bar = strchr(out, '|');
        if (!out[0]) MessageBoxW(g_win, L"That server has no admin password yet.\n\nOn that device run:  start_server --set-admin-password <password>\n(or set it in Hosting on that device's own panel).", L"Connect", MB_OK | MB_ICONWARNING);
        else if (bar) { *bar = 0; ok = derive_key(pw, out, atoi(bar + 1), g_key); }
        free(out);
    } else MessageBoxW(g_win, L"No Overfield Server answered at that address (TCP 18881).", L"Connect", MB_OK | MB_ICONWARNING);
    SecureZeroMemory(pw, sizeof pw);
    if (ok) { g_haskey = 1; char *o2; int r = http_raw("GET", "/admin/host/status", "", 0, &o2, NULL); if (r == 1) free(o2); ok = r == 1;
              if (r == -1) MessageBoxW(g_win, L"Wrong admin password.", L"Connect", MB_OK | MB_ICONWARNING); }
    if (!ok) { strcpy(g_host, old); g_remote = oldr; g_haskey = oldk; memcpy(g_key, oldkey, 32); return; }
    save_conn(); g_lognext = 0; note(L"Connected to %hs.", g_host);
}

static void do_hosting(void) {
    char *js; if (!http("GET", "/admin/host/status", "", 0, &js)) { MessageBoxW(g_win, L"The server didn't answer.", L"Hosting", MB_OK); return; }
    static const char *keys[] = {"display_name", "tunnel_address", "download_link", "tunnel", "upnp", "lan_discovery"};
    wchar_t cur[6][600]; char v[1200];
    for (int i = 0; i < 6; i++) { json_get(js, "\"settings\"", keys[i], v, sizeof v); if (i >= 4) strcpy(v, strcmp(v, "false") ? "yes" : "no"); MultiByteToWideChar(CP_UTF8, 0, v, -1, cur[i], 600); }
    char rt[300], lcode[32]; json_get(js, NULL, "router", rt, sizeof rt); json_get(js, NULL, "lan_code", lcode, sizeof lcode); free(js);
    wchar_t intro[900]; swprintf(intro, 900, L"Home network code %hs\nRouter: %hs", lcode, rt);
    const wchar_t *lab[] = {L"Display name (shown in the login window and on the download page)", L"Internet address (playit.gg, filled in by itself)",
                            L"Download link for Rozefield.zip (e.g. Google Drive), tried before this server", L"Players from anywhere through playit.gg (auto / off)", L"Open router ports automatically (yes / no)",
                            L"Answer players searching the home network (yes / no)", L"Start with Windows, in the tray (yes / no)", L"New admin password for connecting from another device (empty = keep)"};
    const wchar_t *init[8]; for (int i = 0; i < 6; i++) init[i] = cur[i];
    init[6] = g_remote ? L"(only on that device)" : autostart_on() ? L"yes" : L"no"; init[7] = L"";
    int n = g_remote ? 6 : 8;
    if (!ask(L"Hosting", intro, n, lab, init, 4 | (1 << (8 + 7)))) return;
    char b[8192] = "{";
    for (int i = 0; i < 6; i++) json_put(b, sizeof b, keys[i], g_dlg_out[i], i >= 4);
    strcat(b, "}");
    int ok; wchar_t *r = host_call("POST", "/admin/host/settings", b, (int)strlen(b), &ok);
    wchar_t msg[2000]; swprintf(msg, 2000, L"Settings: %ls", r); free(r);
    if (!g_remote) {
        int on = g_dlg_out[6][0] == L'y' || g_dlg_out[6][0] == L'Y'; autostart_set(on);
        wcscat(msg, on ? L"\nStarts with Windows: on (in the tray)." : L"\nStarts with Windows: off.");
        if (g_dlg_out[7][0]) {
            char pw[512]; WideCharToMultiByte(CP_UTF8, 0, g_dlg_out[7], -1, pw, sizeof pw, NULL, NULL);
            int ok2; wchar_t *r2 = host_call("POST", "/admin/host/password", pw, (int)strlen(pw), &ok2); SecureZeroMemory(pw, sizeof pw);
            wcscat(msg, L"\nAdmin password: "); wcscat(msg, r2); free(r2);
        }
    }
    MessageBoxW(g_win, msg, L"Hosting", MB_OK | MB_ICONINFORMATION);
}

static void do_imports(void) {
    char *out; if (!http("GET", "/admin/host/imports", "", 0, &out)) { MessageBoxW(g_win, L"The server didn't answer.", L"Imports", MB_OK); return; }
    size_t cap = strlen(out) * 2 + 64; char *t = (char *)malloc(cap); t[0] = 0; size_t l = 0; char *save = NULL;
    for (char *line = strtok_s(out, "\n", &save); line; line = strtok_s(NULL, "\n", &save)) {
        char *f[7] = {0}; int k = 0; char *q = line;
        while (k < 7) { f[k++] = q; char *bar = strchr(q, '|'); if (!bar) break; *bar = 0; q = bar + 1; }
        if (k < 7) continue;
        time_t tt = (time_t)atoll(f[1]); struct tm *lt = localtime(&tt); char when[32] = "";
        if (lt) strftime(when, sizeof when, "%d %b %H:%M", lt);
        l += snprintf(t + l, cap - l, "#%s  %s  %s  %s (%s)%s%s\r\n", f[0], when, f[2][0] ? f[2] : "?", !strcmp(f[5], "ok") ? "imported" : "REFUSED",
                      f[4], f[6][0] ? ": " : "", f[6]);
    }
    if (!l) strcpy(t, "No imports yet.");
    wchar_t *w = wide(t); free(t); free(out);
    const wchar_t *lab[] = {L"Import number to undo (e.g. 3) - leave empty to close", L"Imports, newest first"}; const wchar_t *init[] = {L"", w};
    int r = ask(L"Imported accounts", L"Undo puts the account back as it was before (or removes it if it was new). The player must be offline.", 2, lab, init, 2 | 4);
    free(w);
    if (!r || !g_dlg_out[0][0]) return;
    int id = _wtoi(g_dlg_out[0][0] == L'#' ? g_dlg_out[0] + 1 : g_dlg_out[0]); if (id <= 0) return;
    wchar_t q[100]; swprintf(q, 100, L"Undo import #%d?", id);
    if (MessageBoxW(g_win, q, L"Imported accounts", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    char b[32]; snprintf(b, sizeof b, "%d", id); int ok; wchar_t *res = host_call("POST", "/admin/host/undo_import", b, (int)strlen(b), &ok);
    MessageBoxW(g_win, res, L"Imported accounts", MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONWARNING)); free(res);
}

static void do_move(void) {
    int r = MessageBoxW(g_win, L"Move this server to another device.\n\nYes: export everything (accounts, chat, photos, settings, game update) to one file.\nNo: import a file exported from another server (replaces this server's data after a restart; the current data is kept).",
                        L"Move server", MB_YESNOCANCEL | MB_ICONQUESTION);
    if (r == IDYES) {
        wchar_t fn[MAX_PATH] = L"Rozefield server export.zip"; OPENFILENAMEW of = {0}; of.lStructSize = sizeof of; of.hwndOwner = g_win;
        of.lpstrFilter = L"Server export (*.zip)\0*.zip\0"; of.lpstrFile = fn; of.nMaxFile = MAX_PATH; of.lpstrDefExt = L"zip"; of.Flags = OFN_OVERWRITEPROMPT;
        if (!GetSaveFileNameW(&of)) return;
        note(L"Exporting the server..."); char *out; int len;
        if (http_raw("GET", "/admin/host/export", "", 0, &out, &len) != 1) { MessageBoxW(g_win, L"The server didn't answer.", L"Move server", MB_OK); return; }
        HANDLE f = CreateFileW(fn, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); DWORD w = 0;
        if (f != INVALID_HANDLE_VALUE) { WriteFile(f, out, len, &w, NULL); CloseHandle(f); }
        free(out);
        wchar_t m[MAX_PATH + 300]; swprintf(m, MAX_PATH + 300, w == (DWORD)len ? L"Saved (%d MB):\n%ls\n\nOn the new device: start Overfield Server, then Move server > No (import) and pick this file." : L"Couldn't write %d MB to\n%ls", len >> 20, fn);
        MessageBoxW(g_win, m, L"Move server", MB_OK);
    } else if (r == IDNO) {
        wchar_t fn[MAX_PATH] = L""; OPENFILENAMEW of = {0}; of.lStructSize = sizeof of; of.hwndOwner = g_win;
        of.lpstrFilter = L"Server export (*.zip)\0*.zip\0"; of.lpstrFile = fn; of.nMaxFile = MAX_PATH; of.Flags = OFN_FILEMUSTEXIST;
        if (!GetOpenFileNameW(&of)) return;
        HANDLE f = CreateFileW(fn, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (f == INVALID_HANDLE_VALUE) { MessageBoxW(g_win, L"Couldn't open that file.", L"Move server", MB_OK); return; }
        DWORD sz = GetFileSize(f, NULL), got = 0; char *data = (char *)malloc(sz + 1); ReadFile(f, data, sz, &got, NULL); CloseHandle(f);
        int ok; wchar_t *res = host_call("POST", "/admin/host/import", data, (int)got, &ok); free(data);
        if (ok && MessageBoxW(g_win, res, L"Move server - restart now?", MB_YESNO | MB_ICONQUESTION) == IDYES) CloseHandle(CreateThread(NULL, 0, restart_thread, NULL, 0, NULL));
        else if (!ok) MessageBoxW(g_win, res, L"Move server", MB_OK | MB_ICONWARNING);
        free(res);
    }
}

static void do_package(void) {
    char *out; if (!http("GET", "/admin/host/package", "", 0, &out)) { MessageBoxW(g_win, L"The server didn't answer.", L"Game package", MB_OK); return; }
    char st[32] = "", file[MAX_PATH] = "", err[300] = ""; long long done = 0, total = 0;
    { char *f[5] = {0}; int k = 0; char *q = out; while (k < 5) { f[k++] = q; char *bar = strchr(q, '|'); if (!bar) break; *bar = 0; q = bar + 1; }
      if (k == 5) { snprintf(st, sizeof st, "%s", f[0]); done = atoll(f[1]); total = atoll(f[2]); snprintf(file, sizeof file, "%s", f[3]); snprintf(err, sizeof err, "%s", f[4]); } }
    free(out);
    wchar_t m[1200];
    if (!strcmp(st, "building")) { swprintf(m, 1200, L"Building Rozefield.zip: %d%% (%lld of %lld MB).", total ? (int)(done * 100 / total) : 0, done >> 20, total >> 20); MessageBoxW(g_win, m, L"Game package", MB_OK); return; }
    if (!strcmp(st, "done")) swprintf(m, 1200, L"Ready: %hs\n\nPlayers download it from this server's page (http://<server name>/) or from your Drive link.\n\nBuild it again now (after a game update)?", file);
    else if (!strcmp(st, "failed")) swprintf(m, 1200, L"The last build failed: %hs\n\nTry again?", err);
    else wcscpy(m, L"Build Rozefield.zip for players: the Overfield game folder next to the Server folder, with this server set as the default.\n\nIt can take a few minutes (several GB). Build now?");
    if (MessageBoxW(g_win, m, L"Game package", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    int ok; wchar_t *r = host_call("POST", "/admin/host/package", "", 0, &ok);
    MessageBoxW(g_win, ok ? L"Building in the background. Press Game package again to see how far it is." : r, L"Game package", MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONWARNING)); free(r);
}


/* ---------------------------------------------------------------- Share with players */
static HWND g_sh_edit[4], g_sh_warn; static char g_sh_msg[2000];
static void to_clipboard(const wchar_t *t) {
    if (!OpenClipboard(g_win)) return; EmptyClipboard();
    size_t n = (wcslen(t) + 1) * sizeof(wchar_t); HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, n);
    if (h) { memcpy(GlobalLock(h), t, n); GlobalUnlock(h); SetClipboardData(CF_UNICODETEXT, h); }
    CloseClipboard();
}
static void share_fill(HWND d) {
    char *js; if (!http("GET", "/admin/host/status", "", 0, &js)) { SetWindowTextW(g_sh_warn, L"The server didn't answer."); return; }
    char code[32], lcode[32], name[256], link[512], router[300], pub[64], lan[64], pkg[400], tun[300];
    json_get(js, NULL, "invite_code", code, sizeof code); json_get(js, NULL, "lan_code", lcode, sizeof lcode);
    json_get(js, "\"settings\"", "tunnel_address", tun, sizeof tun);
    name[0] = 0; json_get(js, "\"settings\"", "download_link", link, sizeof link);
    json_get(js, NULL, "router", router, sizeof router); json_get(js, NULL, "public_ip", pub, sizeof pub); json_get(js, NULL, "lan_ip", lan, sizeof lan);
    json_get(js, NULL, "package", pkg, sizeof pkg); free(js);
    char dl[600]; if (link[0]) snprintf(dl, sizeof dl, "%s", link); else snprintf(dl, sizeof dl, "http://%s/", tun[0] ? tun : name[0] ? name : pub[0] ? pub : lan);
    const char *vals[3] = {lcode[0] ? lcode : "(unknown)", tun[0] ? tun : code[0] ? code : "(internet address unknown)", dl};
    for (int i = 0; i < 3; i++) { wchar_t w[600]; MultiByteToWideChar(CP_UTF8, 0, vals[i], -1, w, 600); SetWindowTextW(g_sh_edit[i], w); }
    wchar_t warn[700];
    if (tun[0]) swprintf(warn, 700, L"Internet: through playit.gg (%hs) - works with any router or internet provider.", tun);
    else if (!strncmp(router, "open", 4)) swprintf(warn, 700, L"Router: %hs", router);
    else swprintf(warn, 700, L"Internet players can't reach you yet: your router or internet provider blocks them. Easiest: press Use playit.gg (free, works with any connection). "
                             L"Or forward TCP 18880 to %hs in your router. (Same Wi-Fi works now.)", lan);
    if (strncmp(pkg, "done", 4) && !link[0]) wcscat(warn, L"\nThe game download needs Game package first (or a Drive link in Hosting).");
    SetWindowTextW(g_sh_warn, warn);
    const char *join = tun[0] ? tun : name[0] ? name : code;
    snprintf(g_sh_msg, sizeof g_sh_msg,
             "Join my OverField server (Rozefield)!\r\n"
             "1. Download the game: %s\r\n"
             "   (Already have OverField? Overfield Backup > Play on Rozefield does it with your own game.)\r\n"
             "2. Start launcher.exe in the Overfield folder.\r\n"
             "3. In the login window press + and enter: %s - then Create account (or Bring my account).\r\n"
             "Same Wi-Fi as me? Use %s instead, or press the search button.", dl, join, lcode);
}
/* playit.gg: a free tunnel that gives this server an internet address through any router or provider (CGNAT) */
static void do_playit(HWND owner) {   /* the server sets playit.gg up itself; the host only signs in once */
    if (MessageBoxW(owner, L"Use playit.gg so anyone can join from anywhere, with any router or internet provider?\n\n"
                           L"Overfield Server sets it up by itself. The first time only, a playit.gg page opens: sign in there (free). "
                           L"Players install nothing; the address never changes.", L"Use playit.gg", MB_OKCANCEL | MB_ICONINFORMATION) != IDOK) return;
    int ok; wchar_t *r = host_call("POST", "/admin/host/playit", "", 0, &ok);
    note(L"playit.gg: %ls", r); free(r);
}
static LRESULT CALLBACK ShareProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CTLCOLOREDIT: case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)w, (HWND)l == g_sh_warn ? RGB(133, 79, 11) : C_TXT); SetBkColor((HDC)w, (HWND)l == g_sh_warn ? RGB(250, 238, 218) : C_PANEL);
        { static HBRUSH wb; if (!wb) wb = CreateSolidBrush(RGB(250, 238, 218)); return (LRESULT)((HWND)l == g_sh_warn ? wb : br_panel); }
    case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); FillRect((HDC)w, &r, br_panel); return 1; }
    case WM_COMMAND: {
        int id = LOWORD(w);
        if (id >= 100 && id < 103) { wchar_t t[600]; GetWindowTextW(g_sh_edit[id - 100], t, 600); to_clipboard(t); SetWindowTextW(GetDlgItem(h, id), L"Copied"); }
        else if (id == 110) { wchar_t t[2000]; MultiByteToWideChar(CP_UTF8, 0, g_sh_msg, -1, t, 2000); to_clipboard(t); SetWindowTextW(GetDlgItem(h, 110), L"Copied - paste it in chat"); }
        else if (id == 112) { do_playit(h); share_fill(h); }
        else if (id == 111) { SetWindowTextW(g_sh_warn, L"Asking the router\x2026"); UpdateWindow(h); char *o; if (http("POST", "/admin/host/router", "", 0, &o)) free(o); share_fill(h); }
        else if (id == IDCANCEL) DestroyWindow(h);
        return 0; }
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: EnableWindow(g_win, TRUE); SetForegroundWindow(g_win); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void do_share(void) {
    static int reg; if (!reg) { WNDCLASSW wc = {0}; wc.lpfnWndProc = ShareProc; wc.hInstance = GetModuleHandleW(NULL); wc.lpszClassName = L"RzShare"; wc.hCursor = LoadCursor(NULL, IDC_ARROW); RegisterClassW(&wc); reg = 1; }
    int W = 720, H = 400; RECT pr; GetWindowRect(g_win, &pr);
    HWND d = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"RzShare", L"Share with players", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                             (pr.left + pr.right - W) / 2, (pr.top + pr.bottom - H) / 2, W, H, g_win, NULL, GetModuleHandleW(NULL), NULL);
    const wchar_t *lab[] = {L"Same Wi-Fi (invite code)", L"Internet (anywhere)", L"Game download"};
    for (int i = 0; i < 3; i++) {
        int y = 18 + i * 44;
        HWND s = CreateWindowW(L"STATIC", lab[i], WS_CHILD | WS_VISIBLE, 18, y + 6, 170, 22, d, NULL, NULL, NULL); SendMessageW(s, WM_SETFONT, (WPARAM)f_small, TRUE);
        g_sh_edit[i] = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_READONLY | ES_AUTOHSCROLL, 190, y + 2, 300, 28, d, NULL, NULL, NULL);
        SendMessageW(g_sh_edit[i], WM_SETFONT, (WPARAM)(i < 2 ? f_mono : f_body), TRUE);
        HWND b = CreateWindowW(L"BUTTON", L"Copy", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 500, y, 96, 30, d, (HMENU)(INT_PTR)(100 + i), NULL, NULL); SendMessageW(b, WM_SETFONT, (WPARAM)f_small, TRUE);
    }
    g_sh_warn = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE, 18, 200, W - 40, 70, d, NULL, NULL, NULL); SendMessageW(g_sh_warn, WM_SETFONT, (WPARAM)f_small, TRUE);
    HWND b1 = CreateWindowW(L"BUTTON", L"Copy invite message", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 18, 290, 220, 34, d, (HMENU)110, NULL, NULL);
    HWND b2 = CreateWindowW(L"BUTTON", L"Check router again", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 248, 290, 170, 34, d, (HMENU)111, NULL, NULL);
    HWND b3 = CreateWindowW(L"BUTTON", L"Close", WS_CHILD | WS_VISIBLE | WS_TABSTOP, W - 124, 290, 96, 34, d, (HMENU)IDCANCEL, NULL, NULL);
    HWND b4 = CreateWindowW(L"BUTTON", L"Use playit.gg\x2026", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 428, 290, 140, 34, d, (HMENU)112, NULL, NULL); SendMessageW(b4, WM_SETFONT, (WPARAM)f_small, TRUE);
    HWND hint = CreateWindowW(L"STATIC", L"The invite message has the download link, the code (or fixed name) and 3 steps, ready to paste in chat.", WS_CHILD | WS_VISIBLE, 18, 332, W - 40, 22, d, NULL, NULL, NULL);
    SendMessageW(b1, WM_SETFONT, (WPARAM)f_small, TRUE); SendMessageW(b2, WM_SETFONT, (WPARAM)f_small, TRUE); SendMessageW(b3, WM_SETFONT, (WPARAM)f_small, TRUE); SendMessageW(hint, WM_SETFONT, (WPARAM)f_small, TRUE);
    share_fill(d);
    EnableWindow(g_win, FALSE); ShowWindow(d, SW_SHOW);
}


static void fill(HDC dc, RECT r, COLORREF c, int rad);
static void txt(HDC dc, HFONT f, COLORREF c, RECT r, const wchar_t *s, UINT fmt);
/* ---------------------------------------------------------------- setup wizard
 * 1 Name (display name, start with Windows)  2 Who joins (me / Wi-Fi / internet)  3 Address (playit.gg)
 * 4 Letting friends in (Windows Firewall, router)  5 Share (game zip, Drive link, invite message).
 * Opens from the sidebar's Setup only (never by itself). Everything is also in Hosting. */
enum { W_NAME, W_WHO, W_ADDR, W_ROUTER, W_SHARE, W_N };
static HWND g_wz, g_wzc[W_N][8], g_wz_back, g_wz_next, g_wz_note[W_N]; static int g_wz_step, g_wz_who = 2, g_wz_addr_ok;
static int setup_done(void) { char p[MAX_PATH]; conn_ini(p); return GetPrivateProfileIntA("setup", "done", 0, p); }
static void setup_mark(void) { char p[MAX_PATH]; conn_ini(p); WritePrivateProfileStringA("setup", "done", "1", p); }
static void wz_note(int step, COLORREF c, const wchar_t *fmt, ...) {
    wchar_t b[700]; va_list ap; va_start(ap, fmt); vswprintf(b, 700, fmt, ap); va_end(ap);
    SetWindowTextW(g_wz_note[step], b); SetWindowLongPtrW(g_wz_note[step], GWLP_USERDATA, (LONG_PTR)c); InvalidateRect(g_wz_note[step], NULL, TRUE);
}
static void wz_show(void) {
    for (int st = 0; st < W_N; st++) {
        for (int i = 0; i < 8; i++) if (g_wzc[st][i]) ShowWindow(g_wzc[st][i], st == g_wz_step ? SW_SHOW : SW_HIDE);
        ShowWindow(g_wz_note[st], st == g_wz_step ? SW_SHOW : SW_HIDE);
    }
    if (g_wz_step == W_ROUTER) {   /* router part only for internet play; autostart/firewall only on this PC */
        ShowWindow(g_wzc[W_ROUTER][1], g_wz_who == 2 ? SW_SHOW : SW_HIDE); ShowWindow(g_wzc[W_ROUTER][2], g_wz_who == 2 ? SW_SHOW : SW_HIDE);
    }
    if (g_wz_step == W_NAME && g_remote) ShowWindow(g_wzc[W_NAME][2], SW_HIDE);
    EnableWindow(g_wz_back, g_wz_step > 0);
    SetWindowTextW(g_wz_next, g_wz_step == W_SHARE || (g_wz_step == W_WHO && g_wz_who == 0) ? L"Finish" : L"Next");
    InvalidateRect(g_wz, NULL, TRUE);
}
static void wz_post_setting(const char *key, const wchar_t *val, int boolean) {
    char b[2048] = "{"; json_put(b, sizeof b, key, val, boolean); strcat(b, "}");
    int ok; wchar_t *r = host_call("POST", "/admin/host/settings", b, (int)strlen(b), &ok); free(r);
}
static void wz_firewall(void) {
    if (g_remote) { wz_note(W_ROUTER, C_MUTE, L"Connected to another device: open TCP 18880 (and 80, 18881, 11001) in that device's firewall."); return; }
    int r = firewall_open(g_wz);
    if (r == 2) wz_note(W_ROUTER, C_OK, L"\x2713 Windows Firewall lets players in (TCP 18880, 80, 18881, 11001).");
    else if (r == 1) wz_note(W_ROUTER, C_OK, L"\x2713 Windows Firewall now lets players in (TCP 18880, 80, 18881, 11001).");
    else wz_note(W_ROUTER, C_BAD, L"Windows Firewall wasn't changed (the admin prompt was declined). Press Check again, or run allow_friends.bat as administrator.");
}
static void wz_router(void) {
    char *js; char lan[64] = "this PC";
    if (http("GET", "/admin/host/status", "", 0, &js)) { json_get(js, NULL, "lan_ip", lan, sizeof lan); free(js); }
    SetWindowTextW(g_wzc[W_ROUTER][1], L"Asking the router\x2026"); UpdateWindow(g_wz);
    int ok; wchar_t *r = host_call("POST", "/admin/host/router", "", 0, &ok);
    wchar_t m[900];
    if (!wcsncmp(r, L"open", 4)) swprintf(m, 900, L"\x2713 Router: %ls\n\nTest it: on your phone with Wi-Fi off, open the server's page (http://<your server name>/).", r);
    else swprintf(m, 900, L"! The router didn't open the ports by itself.\nIn your router's page, forward TCP 18880 to %hs (Port Forwarding / Virtual Server), "
                          L"and give this PC a fixed address there. Then press Check again.\n\nTest it: on your phone with Wi-Fi off, open http://<your server name>/.", lan);
    SetWindowTextW(g_wzc[W_ROUTER][1], m); free(r);
}
static void wz_check_addr(void) {   /* the playit.gg address: save it, then reach this server through it */
    wchar_t a[300]; GetWindowTextW(g_wzc[W_ADDR][2], a, 300);
    wchar_t *b = a; while (*b == L' ') b++; wchar_t *e = b + wcslen(b); while (e > b && (e[-1] == L' ' || e[-1] == L'/')) *--e = 0;
    if (!wcsncmp(b, L"tcp://", 6)) b += 6;
    if (!b[0]) { wz_note(W_ADDR, C_BAD, L"Paste the address playit shows for your tunnel first."); return; }
    char body[700] = "{"; json_put(body, sizeof body, "tunnel_address", b, 0); strcat(body, "}");
    int ok; wchar_t *r = host_call("POST", "/admin/host/settings", body, (int)strlen(body), &ok); free(r);
    wz_note(W_ADDR, C_MUTE, L"Checking the address\x2026"); UpdateWindow(g_wz);
    char a8[300]; WideCharToMultiByte(CP_UTF8, 0, b, -1, a8, sizeof a8, NULL, NULL);
    if (!strchr(a8, ':')) { wz_note(W_ADDR, C_BAD, L"The address needs its port too, like word-word.gl.at.ply.gg:12345."); g_wz_addr_ok = 0; return; }
    char *out = NULL; unsigned char nokey[32] = {0};
    g_wz_addr_ok = http_at(a8, 1, nokey, 8000, "GET", "/rozefield/info", "", 0, &out, NULL) == 1 && out && strstr(out, "rozefield-info");
    free(out);
    wz_note(W_ADDR, g_wz_addr_ok ? C_OK : C_BAD, g_wz_addr_ok ? L"\x2713 Players anywhere reach this server at %hs" :
            L"Nothing answered at %hs yet. Check that playit is running and its tunnel goes to local port 18880, then press Check.", a8);
}
static void wz_package_note(void) {
    char *o; if (!http("GET", "/admin/host/package", "", 0, &o)) return;
    long long done = 0, total = 0; char st[32] = ""; sscanf(o, "%31[^|]|%lld|%lld", st, &done, &total); free(o);
    if (!strcmp(st, "building")) wz_note(W_SHARE, C_WARN, L"Building Rozefield.zip: %d%%\x2026 (you can press Finish; it keeps going)", total ? (int)(done * 100 / total) : 0);
    else if (!strcmp(st, "done")) wz_note(W_SHARE, C_OK, L"\x2713 Rozefield.zip is ready on this server's download page.");
    else wz_note(W_SHARE, C_MUTE, L"Players need the game: build Rozefield.zip (several GB, a few minutes), or give them your Drive link.");
}
static void wz_enter(int step) {
    g_wz_step = step; wz_show();
    if (step == W_ROUTER) { wz_firewall();
        if (g_wz_who == 2 && !g_wz_addr_ok) wz_router();
        else SetWindowTextW(g_wzc[W_ROUTER][1], g_wz_who == 2 ? L"\x2713 Internet players come in through playit.gg: nothing to change on your router." :
                                                                L"\x2713 Friends on your Wi-Fi can join now: in their login window, Find on my network."); }
    if (step == W_SHARE) wz_package_note();
}
static void wz_next(void) {
    wchar_t v[256];
    switch (g_wz_step) {
    case W_NAME:
        GetWindowTextW(g_wzc[W_NAME][1], v, 256); if (v[0]) wz_post_setting("display_name", v, 0);
        if (!g_remote) autostart_set(SendMessageW(g_wzc[W_NAME][2], BM_GETCHECK, 0, 0) == BST_CHECKED);
        wz_enter(W_WHO); break;
    case W_WHO:
        for (int i = 0; i < 3; i++) if (SendMessageW(g_wzc[W_WHO][1 + i], BM_GETCHECK, 0, 0) == BST_CHECKED) g_wz_who = i;
        if (g_wz_who == 0) { wz_post_setting("upnp", L"no", 1); setup_mark(); DestroyWindow(g_wz); return; }
        wz_post_setting("upnp", g_wz_who == 2 ? L"yes" : L"no", 1);
        wz_enter(g_wz_who == 2 ? W_ADDR : W_ROUTER); break;
    case W_ADDR:
        if (!g_wz_addr_ok) wz_check_addr();
        if (!g_wz_addr_ok && MessageBoxW(g_wz, L"The playit.gg address isn't answering yet. Continue anyway (you can finish it later in Share > Use playit.gg)?", L"Setup", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
        wz_enter(W_ROUTER); break;
    case W_ROUTER: wz_enter(W_SHARE); break;
    case W_SHARE:
        GetWindowTextW(g_wzc[W_SHARE][2], v, 256); if (v[0]) wz_post_setting("download_link", v, 0);
        setup_mark(); DestroyWindow(g_wz); note(L"Setup finished. Share has everything to send to players."); return;
    }
}
static void wz_back(void) {
    int to = g_wz_step - 1;
    if (g_wz_step == W_ROUTER && g_wz_who == 1) to = W_WHO;
    if (g_wz_step == W_SHARE && g_wz_who == 0) to = W_WHO;
    if (to >= 0) wz_enter(to);
}
static LRESULT CALLBACK WizProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN: {
        COLORREF c = (COLORREF)GetWindowLongPtrW((HWND)l, GWLP_USERDATA);
        SetTextColor((HDC)w, c ? c : C_TXT); SetBkColor((HDC)w, C_PANEL); return (LRESULT)br_panel; }
    case WM_CTLCOLOREDIT: SetTextColor((HDC)w, C_TXT); SetBkColor((HDC)w, C_FIELD); return (LRESULT)br_field;
    case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); FillRect((HDC)w, &r, br_panel); return 1; }
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        static const wchar_t *names[] = {L"1 Name", L"2 Who joins", L"3 Address", L"4 Letting in", L"5 Share"};
        for (int i = 0; i < W_N; i++) {
            RECT r = {18 + i * 106, 14, 18 + i * 106 + 100, 42};
            int skipped = (g_wz_who != 2 && i == W_ADDR) || (g_wz_who == 0 && i > W_WHO);
            fill(dc, r, i == g_wz_step ? C_ACC : i < g_wz_step && !skipped ? RGB(225, 245, 238) : C_TILE, 10);
            txt(dc, f_small, i == g_wz_step ? RGB(255, 255, 255) : i < g_wz_step && !skipped ? RGB(15, 110, 86) : C_MUTE, r, names[i], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        EndPaint(h, &ps); return 0; }
    case WM_COMMAND: {
        HWND c = (HWND)l;
        if (c == g_wz_next) wz_next();
        else if (c == g_wz_back) wz_back();
        else if (c == g_wzc[W_ADDR][0]) { int ok; wchar_t *r = host_call("POST", "/admin/host/playit", "", 0, &ok); free(r);
                                            wz_note(W_ADDR, C_MUTE, L"Sign in on the playit.gg page that opens (first time only). The address appears here by itself; then press Check."); SetTimer(h, 2, 3000, NULL); }
        else if (c == g_wzc[W_ADDR][6]) { g_wz_addr_ok = 0; wz_check_addr(); }
        else if (c == g_wzc[W_ADDR][2] && HIWORD(w) == EN_CHANGE) g_wz_addr_ok = 0;
        else if (c == g_wzc[W_ROUTER][2]) { wz_firewall(); if (g_wz_who == 2 && !g_wz_addr_ok) wz_router(); }
        else if (c == g_wzc[W_ROUTER][3]) {
            MIB_IPFORWARDROW rt; char gw[64] = "192.168.1.1";
            if (GetBestRoute(inet_addr("8.8.8.8"), 0, &rt) == NO_ERROR) { struct in_addr a; a.s_addr = rt.dwForwardNextHop; snprintf(gw, sizeof gw, "%s", inet_ntoa(a)); }
            char url[96]; snprintf(url, sizeof url, "http://%s/", gw); ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL);
        }
        else if (c == g_wzc[W_SHARE][3]) { int ok; wchar_t *r = host_call("POST", "/admin/host/package", "", 0, &ok); free(r); Sleep(400); wz_package_note(); SetTimer(h, 1, 2000, NULL); }
        else if (c == g_wzc[W_SHARE][4]) { share_fill(NULL); wchar_t t[2000]; MultiByteToWideChar(CP_UTF8, 0, g_sh_msg, -1, t, 2000); to_clipboard(t); SetWindowTextW(c, L"Copied - paste it in chat"); }
        else if (c == g_wzc[W_WHO][1] || c == g_wzc[W_WHO][2] || c == g_wzc[W_WHO][3]) {
            for (int i = 0; i < 3; i++) if (SendMessageW(g_wzc[W_WHO][1 + i], BM_GETCHECK, 0, 0) == BST_CHECKED) g_wz_who = i;
            wz_show(); }
        return 0; }
    case WM_TIMER:
        if (w == 2) {   /* waiting for the server's playit address */
            char *js; char a[300] = "";
            if (http("GET", "/admin/host/status", "", 0, &js)) { json_get(js, "\"settings\"", "tunnel_address", a, sizeof a); free(js); }
            if (a[0]) { KillTimer(h, 2); wchar_t wa[300]; MultiByteToWideChar(CP_UTF8, 0, a, -1, wa, 300); SetWindowTextW(g_wzc[W_ADDR][2], wa); wz_check_addr(); }
            return 0; }
        if (g_wz_step == W_SHARE) wz_package_note(); return 0;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: KillTimer(h, 1); KillTimer(h, 2); g_wz = NULL; EnableWindow(g_win, TRUE); SetForegroundWindow(g_win); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static HWND wz_ctl(const wchar_t *cls, const wchar_t *t, DWORD st, int x, int y, int w, int hh, HFONT f) {
    HWND c = CreateWindowExW(!wcscmp(cls, L"EDIT") ? 0 : 0, cls, t, WS_CHILD | st, x, y, w, hh, g_wz, NULL, NULL, NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)f, TRUE); if (!wcscmp(cls, L"EDIT")) SendMessageW(c, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELONG(6, 6));
    return c;
}
static void do_wizard(void) {
    if (g_wz) { SetForegroundWindow(g_wz); return; }
    static int reg; if (!reg) { WNDCLASSW wc = {0}; wc.lpfnWndProc = WizProc; wc.hInstance = GetModuleHandleW(NULL); wc.lpszClassName = L"RzWizard"; wc.hCursor = LoadCursor(NULL, IDC_ARROW); RegisterClassW(&wc); reg = 1; }
    int W = 580, H = 470; RECT pr; GetWindowRect(g_win, &pr);
    g_wz = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"RzWizard", L"Set up your Rozefield server", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                           (pr.left + pr.right - W) / 2, (pr.top + pr.bottom - H) / 2, W, H, g_win, NULL, GetModuleHandleW(NULL), NULL);
    memset(g_wzc, 0, sizeof g_wzc); g_wz_addr_ok = 0;
    char *js = NULL; char dn[200] = "Rozefield", sn[256] = "";
    if (http("GET", "/admin/host/status", "", 0, &js)) { json_get(js, "\"settings\"", "display_name", dn, sizeof dn); json_get(js, "\"settings\"", "tunnel_address", sn, sizeof sn); free(js); }
    wchar_t w1[200], w2[256]; MultiByteToWideChar(CP_UTF8, 0, dn, -1, w1, 200); MultiByteToWideChar(CP_UTF8, 0, sn, -1, w2, 256);
    int y = 60, X = 22, CWD = W - 60;
    /* 1 name */
    g_wzc[W_NAME][0] = wz_ctl(L"STATIC", L"What should players see as your server's name?", 0, X, y, CWD, 24, f_h);
    g_wzc[W_NAME][1] = wz_ctl(L"EDIT", w1, WS_TABSTOP | ES_AUTOHSCROLL, X, y + 34, CWD, 30, f_body);
    g_wzc[W_NAME][2] = wz_ctl(L"BUTTON", L"Start with Windows, in the tray (the server is up whenever this PC is on)", WS_TABSTOP | BS_AUTOCHECKBOX, X, y + 82, CWD, 26, f_small);
    if (!g_remote && autostart_on()) SendMessageW(g_wzc[W_NAME][2], BM_SETCHECK, BST_CHECKED, 0);
    g_wz_note[W_NAME] = wz_ctl(L"STATIC", L"You can change all of this later in Hosting.", 0, X, y + 124, CWD, 40, f_small);
    /* 2 who */
    g_wzc[W_WHO][0] = wz_ctl(L"STATIC", L"Who will play on your server?", 0, X, y, CWD, 24, f_h);
    const wchar_t *who[] = {L"Only me, on this PC", L"Friends on my Wi-Fi / home network", L"Friends over the internet (free playit.gg address)"};
    for (int i = 0; i < 3; i++) g_wzc[W_WHO][1 + i] = wz_ctl(L"BUTTON", who[i], WS_TABSTOP | BS_AUTORADIOBUTTON | (i == 0 ? WS_GROUP : 0), X, y + 36 + i * 36, CWD, 30, f_body);
    SendMessageW(g_wzc[W_WHO][1 + g_wz_who], BM_SETCHECK, BST_CHECKED, 0);
    g_wz_note[W_WHO] = wz_ctl(L"STATIC", L"Same Wi-Fi friends join with the home-network code or the search button in their login window.", 0, X, y + 150, CWD, 40, f_small);
    /* 3 address */
    g_wzc[W_ADDR][0] = wz_ctl(L"BUTTON", L"Set up playit.gg (free; you sign in once, nothing to install)", WS_TABSTOP, X, y, CWD, 32, f_small);
    g_wzc[W_ADDR][1] = wz_ctl(L"STATIC", L"Overfield Server runs playit by itself and makes the tunnel. Or paste an address you already have:", 0, X, y + 44, CWD, 22, f_small);
    g_wzc[W_ADDR][4] = wz_ctl(L"STATIC", L"Internet address (like word-word.gl.at.ply.gg:12345)", 0, X, y + 76, CWD, 20, f_small);
    g_wzc[W_ADDR][2] = wz_ctl(L"EDIT", w2, WS_TABSTOP | ES_AUTOHSCROLL, X, y + 100, CWD - 120, 30, f_body);
    g_wzc[W_ADDR][6] = wz_ctl(L"BUTTON", L"Check", WS_TABSTOP, X + CWD - 110, y + 100, 110, 30, f_small);
    g_wz_note[W_ADDR] = wz_ctl(L"STATIC", sn[0] ? L"An address is already set: press Next, or paste a new one and press Check." :
                               L"Works with any router or internet provider. Players install nothing; they type this address in the login window.", 0, X, y + 146, CWD, 60, f_small);
    if (sn[0]) g_wz_addr_ok = 1;
    /* 4 letting friends in */
    g_wzc[W_ROUTER][0] = wz_ctl(L"STATIC", L"Letting friends in", 0, X, y, CWD, 24, f_h);
    g_wz_note[W_ROUTER] = wz_ctl(L"STATIC", L"", 0, X, y + 34, CWD, 40, f_small);
    g_wzc[W_ROUTER][1] = wz_ctl(L"STATIC", L"", 0, X, y + 80, CWD, 130, f_small);
    g_wzc[W_ROUTER][2] = wz_ctl(L"BUTTON", L"Check again", WS_TABSTOP, X, y + 222, 150, 32, f_small);
    g_wzc[W_ROUTER][3] = wz_ctl(L"BUTTON", L"Open router page", WS_TABSTOP, X + 160, y + 222, 170, 32, f_small);
    /* 5 share */
    g_wzc[W_SHARE][0] = wz_ctl(L"STATIC", L"Invite players", 0, X, y, CWD, 24, f_h);
    g_wzc[W_SHARE][1] = wz_ctl(L"STATIC", L"Drive link for Rozefield.zip (optional, faster downloads)", 0, X, y + 96, CWD, 20, f_small);
    g_wzc[W_SHARE][2] = wz_ctl(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, X, y + 118, CWD, 30, f_body);
    g_wzc[W_SHARE][3] = wz_ctl(L"BUTTON", L"Build game zip", WS_TABSTOP, X, y + 164, 170, 32, f_small);
    g_wzc[W_SHARE][4] = wz_ctl(L"BUTTON", L"Copy invite message", WS_TABSTOP, X + 180, y + 164, 220, 32, f_small);
    g_wz_note[W_SHARE] = wz_ctl(L"STATIC", L"", 0, X, y + 34, CWD, 52, f_small);
    g_wz_back = CreateWindowW(L"BUTTON", L"Back", WS_CHILD | WS_VISIBLE | WS_TABSTOP, X, H - 90, 110, 34, g_wz, NULL, NULL, NULL);
    g_wz_next = CreateWindowW(L"BUTTON", L"Next", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, W - 150, H - 90, 110, 34, g_wz, NULL, NULL, NULL);
    SendMessageW(g_wz_back, WM_SETFONT, (WPARAM)f_body, TRUE); SendMessageW(g_wz_next, WM_SETFONT, (WPARAM)f_body, TRUE);
    EnableWindow(g_win, FALSE); ShowWindow(g_wz, SW_SHOW);
    wz_enter(W_NAME);
}


/* ---------------------------------------------------------------- Push update (this PC -> the connected server PC)
 * Same parts as game/updates.py. Package RZUP1: "RZUP1\n" + {u32 path len, path, u64 size, bytes}. */
static const char *PUSH_KEYS[] = {"code", "data", "patch", "panel", "stub"};
static const wchar_t *PUSH_NAMES[] = {L"Server code + content packs", L"Game data (tables)", L"Game update (patch)", L"Panel app (Overfield Server.exe)", L"Login window + Rozefield link (PCSDKUI.exe, winhttp.dll)"};
static const char *PUSH_PATHS[5][14] = {
    {"rozefield_server.py", "ofproto.py", "requirements.txt", "game/", "tools/", "proto/", "start_server.bat", "start_server.sh", "install_linux.sh", "setup_python.bat", "allow_friends.bat", "README.md", "Hosting guide.md", "packs/"},
    {"data/", "data-merged/", "data-merged.zip"}, {"patch/"}, {"Overfield Server.exe"}, {"sdk_stub/PCSDKUI.exe", "link_relay/winhttp.dll"}};
struct pbuf { char *b; size_t n, cap; long long newest; int files; long long bytes; };
static void pb_put(struct pbuf *p, const void *d, size_t n) {
    if (!p->b && p->cap == (size_t)-1) return;
    if (p->n + n > p->cap) { size_t c = (p->n + n) * 2; char *nb = (char *)realloc(p->b, c); if (!nb) return; p->b = nb; p->cap = c; }
    memcpy(p->b + p->n, d, n); p->n += n;
}
static int skip_name(const char *f) {
    size_t l = strlen(f); const char *ext[] = {".pyc", ".tmp", ".log"};
    for (int i = 0; i < 3; i++) if (l > 4 && !_stricmp(f + l - 4, ext[i])) return 1;
    return !strcmp(f, "__pycache__");
}
static void push_file(struct pbuf *p, const char *rel, int collect) {   /* rel uses '/' */
    char full[MAX_PATH]; snprintf(full, sizeof full, "%s%s", g_dir, rel); for (char *c = full; *c; c++) if (*c == '/') *c = '\\';
    WIN32_FILE_ATTRIBUTE_DATA fa; if (!GetFileAttributesExA(full, GetFileExInfoStandard, &fa)) return;
    long long t = ((((long long)fa.ftLastWriteTime.dwHighDateTime) << 32) | fa.ftLastWriteTime.dwLowDateTime) / 10000000LL - 11644473600LL;
    long long sz = (((long long)fa.nFileSizeHigh) << 32) | fa.nFileSizeLow;
    if (t > p->newest) p->newest = t; p->files++; p->bytes += sz;
    if (!collect) return;
    HANDLE f = CreateFileA(full, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL); if (f == INVALID_HANDLE_VALUE) return;
    char *d = (char *)malloc((size_t)sz + 1); DWORD got = 0; ReadFile(f, d, (DWORD)sz, &got, NULL); CloseHandle(f);
    unsigned int pl = (unsigned int)strlen(rel); unsigned long long z = got;
    pb_put(p, &pl, 4); pb_put(p, rel, pl); pb_put(p, &z, 8); pb_put(p, d, got); free(d);
}
static void push_tree(struct pbuf *p, const char *rel, int collect) {   /* rel ends with '/' */
    char pat[MAX_PATH]; snprintf(pat, sizeof pat, "%s%s*", g_dir, rel); for (char *c = pat; *c; c++) if (*c == '/') *c = '\\';
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd); if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..") || skip_name(fd.cFileName)) continue;
        char r2[MAX_PATH]; snprintf(r2, sizeof r2, "%s%s%s", rel, fd.cFileName, (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? "/" : "");
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) push_tree(p, r2, collect); else push_file(p, r2, collect);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}
static void push_part(struct pbuf *p, int part, int collect) {
    for (int i = 0; i < 14 && PUSH_PATHS[part][i]; i++) {
        const char *r = PUSH_PATHS[part][i]; size_t l = strlen(r);
        if (r[l - 1] == '/') push_tree(p, r, collect); else push_file(p, r, collect);
    }
}
static HWND g_pu_chk[5], g_pu_note; static long long g_pu_remote[5];
static void fmt_when(long long t, wchar_t *o) {
    if (!t) { wcscpy(o, L"none"); return; }
    time_t tt = (time_t)t; struct tm *lt = localtime(&tt); if (!lt) { wcscpy(o, L"?"); return; }
    wcsftime(o, 40, L"%d %b %H:%M", lt);
}
static void push_send(HWND d, int rollback) {
    if (!g_remote) return;
    if (rollback) {
        if (MessageBoxW(d, L"Go back to the server PC's previous version? Players are told and the server restarts in 1 minute.", L"Roll back", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
        int ok; wchar_t *r = host_call("POST", "/admin/host/rollback", "", 0, &ok); SetWindowTextW(g_pu_note, r); free(r); return;
    }
    struct pbuf p = {0}; int any = 0; pb_put(&p, "RZUP1\n", 6);
    for (int i = 0; i < 5; i++) if (SendMessageW(g_pu_chk[i], BM_GETCHECK, 0, 0) == BST_CHECKED) { push_part(&p, i, 1); any = 1; }
    if (!any) { SetWindowTextW(g_pu_note, L"Tick at least one part."); free(p.b); return; }
    wchar_t q[200]; swprintf(q, 200, L"Send %.1f MB to %hs? Players are told and the server restarts in 1 minute.", p.n / 1048576.0, g_host);
    if (MessageBoxW(d, q, L"Push update", MB_YESNO | MB_ICONQUESTION) != IDYES) { free(p.b); return; }
    SetWindowTextW(g_pu_note, L"Sending\x2026"); UpdateWindow(d);
    g_http_timeout = 600000; int ok; wchar_t *r = host_call("POST", "/admin/host/update", p.b, (int)p.n, &ok); g_http_timeout = 20000;
    free(p.b); SetWindowTextW(g_pu_note, r); free(r);
}
static LRESULT CALLBACK PushProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN: SetTextColor((HDC)w, C_TXT); SetBkColor((HDC)w, C_PANEL); return (LRESULT)br_panel;
    case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); FillRect((HDC)w, &r, br_panel); return 1; }
    case WM_COMMAND:
        if (LOWORD(w) == 201) push_send(h, 0);
        else if (LOWORD(w) == 202) push_send(h, 1);
        else if (LOWORD(w) == IDCANCEL) DestroyWindow(h);
        return 0;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: EnableWindow(g_win, TRUE); SetForegroundWindow(g_win); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void do_push(void) {
    if (!g_remote) { MessageBoxW(g_win, L"Push update sends this PC's server files to another server PC.\n\nConnect to the server PC first (Connect\x2026 at the bottom), then press Push update.", L"Push update", MB_OK | MB_ICONINFORMATION); return; }
    char *out; memset(g_pu_remote, 0, sizeof g_pu_remote);
    if (!http("GET", "/admin/host/version", "", 0, &out)) { MessageBoxW(g_win, L"The server PC didn't answer (or runs an older version without updates: copy rozefield_server.py and game\\updates.py to it once by hand).", L"Push update", MB_OK | MB_ICONWARNING); return; }
    char *save = NULL;
    for (char *line = strtok_s(out, "\n", &save); line; line = strtok_s(NULL, "\n", &save)) {
        char k[16]; long long t = 0; if (sscanf(line, "%15[^|]|%lld", k, &t) == 2) for (int i = 0; i < 5; i++) if (!strcmp(k, PUSH_KEYS[i])) g_pu_remote[i] = t;
    }
    free(out);
    static int reg; if (!reg) { WNDCLASSW wc = {0}; wc.lpfnWndProc = PushProc; wc.hInstance = GetModuleHandleW(NULL); wc.lpszClassName = L"RzPush"; wc.hCursor = LoadCursor(NULL, IDC_ARROW); RegisterClassW(&wc); reg = 1; }
    int W = 640, H = 420; RECT pr; GetWindowRect(g_win, &pr);
    HWND d = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"RzPush", L"Push update to the server PC", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                             (pr.left + pr.right - W) / 2, (pr.top + pr.bottom - H) / 2, W, H, g_win, NULL, GetModuleHandleW(NULL), NULL);
    wchar_t head[300]; swprintf(head, 300, L"From this PC to %hs. Accounts, chat, photos and settings on the server PC are never sent or changed.", g_host);
    HWND hs = CreateWindowW(L"STATIC", head, WS_CHILD | WS_VISIBLE, 18, 14, W - 40, 40, d, NULL, NULL, NULL); SendMessageW(hs, WM_SETFONT, (WPARAM)f_small, TRUE);
    for (int i = 0; i < 5; i++) {
        struct pbuf p = {0}; p.cap = (size_t)-1; push_part(&p, i, 0);
        wchar_t a[40], b[40], lb[300]; fmt_when(p.newest, a); fmt_when(g_pu_remote[i], b);
        int newer = p.files && p.newest > g_pu_remote[i] + 2;
        swprintf(lb, 300, L"%ls   \x00B7   this PC: %ls (%d files, %.1f MB)   \x00B7   server PC: %ls%ls", PUSH_NAMES[i], a, p.files, p.bytes / 1048576.0, b, newer ? L"   \x2190 newer here" : L"");
        g_pu_chk[i] = CreateWindowW(L"BUTTON", lb, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 18, 64 + i * 40, W - 40, 32, d, NULL, NULL, NULL);
        SendMessageW(g_pu_chk[i], WM_SETFONT, (WPARAM)f_small, TRUE);
        if (i == 0 || newer) SendMessageW(g_pu_chk[i], BM_SETCHECK, BST_CHECKED, 0);
        if (!p.files) EnableWindow(g_pu_chk[i], FALSE);
    }
    g_pu_note = CreateWindowW(L"STATIC", L"Ticked: server code, plus every part that is newer on this PC. The server PC keeps a copy of what it replaces (Roll back).", WS_CHILD | WS_VISIBLE, 18, 270, W - 40, 50, d, NULL, NULL, NULL);
    SendMessageW(g_pu_note, WM_SETFONT, (WPARAM)f_small, TRUE);
    HWND b1 = CreateWindowW(L"BUTTON", L"Push update", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 18, 330, 160, 34, d, (HMENU)201, NULL, NULL);
    HWND b2 = CreateWindowW(L"BUTTON", L"Roll back last update", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 188, 330, 190, 34, d, (HMENU)202, NULL, NULL);
    HWND b3 = CreateWindowW(L"BUTTON", L"Close", WS_CHILD | WS_VISIBLE | WS_TABSTOP, W - 124, 330, 96, 34, d, (HMENU)IDCANCEL, NULL, NULL);
    SendMessageW(b1, WM_SETFONT, (WPARAM)f_body, TRUE); SendMessageW(b2, WM_SETFONT, (WPARAM)f_small, TRUE); SendMessageW(b3, WM_SETFONT, (WPARAM)f_small, TRUE);
    EnableWindow(g_win, FALSE); ShowWindow(d, SW_SHOW);
}

/* ---------------------------------------------------------------- deleted player library */
struct del_entry { char file[160], uid[80], date[32], status[24]; wchar_t name[64]; int pid, level, chars, stars; };
static struct del_entry g_del[512];
static int g_ndel, g_del_map[512], g_del_shown;
static HWND g_dl_win, g_dl_search, g_dl_list, g_dl_info, g_dl_head;

static void del_update_info(void) {
    int s = (int)SendMessageW(g_dl_list, LB_GETCURSEL, 0, 0);
    if (s < 0 || s >= g_del_shown) {
        SetWindowTextW(g_dl_info, g_ndel ? L"Select an archived player above to restore or permanently purge." : L"No deleted saves in save\\deleted.");
        return;
    }
    struct del_entry *e = &g_del[g_del_map[s]];
    wchar_t b[320];
    swprintf(b, 320, L"Selected: %ls  (UID %d, Lv %d, %d chars, %d Starstones, login: %hs)  [%hs]",
             e->name, e->pid, e->level, e->chars, e->stars, e->uid, e->status);
    SetWindowTextW(g_dl_info, b);
}

static void del_filter(void) {
    wchar_t q[80] = L""; GetWindowTextW(g_dl_search, q, 80); _wcslwr(q);
    SendMessageW(g_dl_list, WM_SETREDRAW, FALSE, 0);
    SendMessageW(g_dl_list, LB_RESETCONTENT, 0, 0);
    g_del_shown = 0;
    for (int i = 0; i < g_ndel; i++) {
        struct del_entry *e = &g_del[i];
        wchar_t nm[64]; wcsncpy(nm, e->name, 63); nm[63] = 0; _wcslwr(nm);
        wchar_t idw[32]; swprintf(idw, 32, L"%d", e->pid);
        if (q[0] && !wcsstr(nm, q) && !wcsstr(idw, q)) continue;
        wchar_t row[260];
        swprintf(row, 260, L"%-18.18ls  %-10d  Lv %-3d  %-19hs  %2d ch  %hs",
                 e->name, e->pid, e->level, e->date, e->chars, e->status);
        SendMessageW(g_dl_list, LB_ADDSTRING, 0, (LPARAM)row);
        g_del_map[g_del_shown++] = i;
    }
    SendMessageW(g_dl_list, WM_SETREDRAW, TRUE, 0);
    if (g_del_shown > 0) SendMessageW(g_dl_list, LB_SETCURSEL, 0, 0);
    wchar_t hdr[120]; swprintf(hdr, 120, L"Deleted Player Library  (%d archived save%ls in save\\deleted)", g_ndel, g_ndel == 1 ? L"" : L"s");
    SetWindowTextW(g_dl_head, hdr);
    del_update_info();
}

static void del_reload(void) {
    int ok; wchar_t *r = act("deleted_list", &ok);
    g_ndel = 0;
    if (ok && r && r[0]) {
        char *utf = (char *)malloc(wcslen(r) * 4 + 4);
        WideCharToMultiByte(CP_UTF8, 0, r, -1, utf, (int)(wcslen(r) * 4 + 4), NULL, NULL);
        char *sv = NULL;
        for (char *ln = strtok_s(utf, "\n", &sv); ln && g_ndel < 512; ln = strtok_s(NULL, "\n", &sv)) {
            char *f[9] = {0}; int k = 0; char *p = ln;
            while (k < 9 && p) { f[k++] = p; char *bar = strchr(p, '|'); if (bar) { *bar = 0; p = bar + 1; } else p = NULL; }
            if (k < 9) continue;
            struct del_entry *e = &g_del[g_ndel++];
            memset(e, 0, sizeof *e);
            strncpy(e->file, f[0], sizeof e->file - 1);
            e->pid = atoi(f[1]);
            strncpy(e->uid, f[2], sizeof e->uid - 1);
            MultiByteToWideChar(CP_UTF8, 0, f[3], -1, e->name, 63);
            e->level = atoi(f[4]);
            strncpy(e->date, f[5], sizeof e->date - 1);
            e->chars = atoi(f[6]);
            e->stars = atoi(f[7]);
            strncpy(e->status, f[8], sizeof e->status - 1);
        }
        free(utf);
    }
    free(r);
    del_filter();
}

static LRESULT CALLBACK DelLibProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN: SetTextColor((HDC)w, C_TXT); SetBkColor((HDC)w, C_PANEL); return (LRESULT)br_panel;
    case WM_ERASEBKGND: { RECT r; GetClientRect(h, &r); FillRect((HDC)w, &r, br_panel); return 1; }
    case WM_COMMAND: {
        int id = LOWORD(w), code = HIWORD(w);
        if (id == 300 && code == EN_CHANGE) { del_filter(); return 0; }
        if (id == 301 && code == LBN_SELCHANGE) { del_update_info(); return 0; }
        if (id == 302) { del_reload(); return 0; }
        if (id == 303) {
            if (!g_ndel) return 0;
            if (MessageBoxW(h, L"Permanently delete ALL archived saves in save\\deleted?\n\nThis cannot be undone.", L"Purge all deleted saves", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return 0;
            int ok; wchar_t *r = act("deleted_purge_all\ndays=0", &ok);
            MessageBoxW(h, r, L"Purge all", MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONWARNING)); free(r);
            del_reload(); return 0;
        }
        if (id == 304 || id == 305 || id == 307) {
            int s = (int)SendMessageW(g_dl_list, LB_GETCURSEL, 0, 0);
            if (s < 0 || s >= g_del_shown) { MessageBoxW(h, L"Select a deleted player first.", L"Deleted Player Library", MB_OK); return 0; }
            struct del_entry *e = &g_del[g_del_map[s]];
            char b[512]; int ok; wchar_t *r;
            if (id == 307) {
                wchar_t msg[200]; swprintf(msg, 200, L"Permanently delete %ls (UID %d)?\n\nThis cannot be undone.", e->name, e->pid);
                if (MessageBoxW(h, msg, L"Purge save", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return 0;
                snprintf(b, sizeof b, "deleted_purge\nfile=%s", e->file);
                r = act(b, &ok); MessageBoxW(h, r, L"Purge", MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONWARNING)); free(r);
            } else {
                snprintf(b, sizeof b, "deleted_restore\nfile=%s\nnew_id=%d", e->file, id == 305 ? 1 : 0);
                r = act(b, &ok); MessageBoxW(h, r, L"Restore account", MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONWARNING)); free(r);
            }
            del_reload(); return 0;
        }
        if (id == 306) {
            char p[MAX_PATH + 32]; snprintf(p, sizeof p, "%ssave\\deleted", g_dir);
            ShellExecuteA(NULL, "open", p, NULL, NULL, SW_SHOWNORMAL); return 0;
        }
        if (id == IDCANCEL) { DestroyWindow(h); return 0; }
        return 0;
    }
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: g_dl_win = NULL; EnableWindow(g_win, TRUE); SetForegroundWindow(g_win); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void do_deleted_lib(void) {
    static int reg; if (!reg) { WNDCLASSW wc = {0}; wc.lpfnWndProc = DelLibProc; wc.hInstance = GetModuleHandleW(NULL); wc.lpszClassName = L"RzDelLib"; wc.hCursor = LoadCursor(NULL, IDC_ARROW); RegisterClassW(&wc); reg = 1; }
    int W = 760, H = 470; RECT pr; GetWindowRect(g_win, &pr);
    HWND d = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"RzDelLib", L"Deleted Player Library", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                             (pr.left + pr.right - W) / 2, (pr.top + pr.bottom - H) / 2, W, H, g_win, NULL, GetModuleHandleW(NULL), NULL);
    g_dl_win = d;
    g_dl_head = CreateWindowW(L"STATIC", L"Deleted Player Library", WS_CHILD | WS_VISIBLE, 18, 14, W - 40, 24, d, NULL, NULL, NULL);
    SendMessageW(g_dl_head, WM_SETFONT, (WPARAM)f_h, TRUE);
    HWND sl = CreateWindowW(L"STATIC", L"Search:", WS_CHILD | WS_VISIBLE, 18, 48, 56, 24, d, NULL, NULL, NULL);
    SendMessageW(sl, WM_SETFONT, (WPARAM)f_small, TRUE);
    g_dl_search = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 76, 44, 340, 26, d, (HMENU)300, NULL, NULL);
    SendMessageW(g_dl_search, WM_SETFONT, (WPARAM)f_body, TRUE);
    SendMessageW(g_dl_search, EM_SETCUEBANNER, TRUE, (LPARAM)L"Filter by name or UID...");
    HWND br = CreateWindowW(L"BUTTON", L"Refresh", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 428, 43, 96, 28, d, (HMENU)302, NULL, NULL);
    HWND bp = CreateWindowW(L"BUTTON", L"Purge All", WS_CHILD | WS_VISIBLE | WS_TABSTOP, W - 134, 43, 112, 28, d, (HMENU)303, NULL, NULL);
    SendMessageW(br, WM_SETFONT, (WPARAM)f_small, TRUE); SendMessageW(bp, WM_SETFONT, (WPARAM)f_small, TRUE);
    HWND col = CreateWindowW(L"STATIC", L"Player Name         UID         Lv      Deleted Date         Chars  Status", WS_CHILD | WS_VISIBLE, 22, 80, W - 44, 18, d, NULL, NULL, NULL);
    SendMessageW(col, WM_SETFONT, (WPARAM)f_mono, TRUE);
    g_dl_list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                                18, 100, W - 40, 236, d, (HMENU)301, NULL, NULL);
    SendMessageW(g_dl_list, WM_SETFONT, (WPARAM)f_mono, TRUE);
    g_dl_info = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE, 18, 344, W - 40, 24, d, NULL, NULL, NULL);
    SendMessageW(g_dl_info, WM_SETFONT, (WPARAM)f_small, TRUE);
    HWND b1 = CreateWindowW(L"BUTTON", L"Restore Account", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 18, 378, 150, 34, d, (HMENU)304, NULL, NULL);
    HWND b2 = CreateWindowW(L"BUTTON", L"Restore w/ New ID", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 178, 378, 160, 34, d, (HMENU)305, NULL, NULL);
    HWND b3 = CreateWindowW(L"BUTTON", L"Open Folder", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 348, 378, 120, 34, d, (HMENU)306, NULL, NULL);
    HWND b4 = CreateWindowW(L"BUTTON", L"Purge", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 478, 378, 100, 34, d, (HMENU)307, NULL, NULL);
    HWND b5 = CreateWindowW(L"BUTTON", L"Close", WS_CHILD | WS_VISIBLE | WS_TABSTOP, W - 118, 378, 96, 34, d, (HMENU)IDCANCEL, NULL, NULL);
    SendMessageW(b1, WM_SETFONT, (WPARAM)f_body, TRUE); SendMessageW(b2, WM_SETFONT, (WPARAM)f_small, TRUE);
    SendMessageW(b3, WM_SETFONT, (WPARAM)f_small, TRUE); SendMessageW(b4, WM_SETFONT, (WPARAM)f_small, TRUE);
    SendMessageW(b5, WM_SETFONT, (WPARAM)f_small, TRUE);
    del_reload();
    EnableWindow(g_win, FALSE); ShowWindow(d, SW_SHOW);
}

#ifdef MASTER
#include "master.inc"   /* private build only, not in this repo */
#endif

static void do_action(int a) {
    struct pl *p = sel(); char b[8192]; int ok; wchar_t *r;
    if (a >= A_FIRST && a < A_LAST && !p) { MessageBoxW(g_win, L"Choose a player in the list first.", L"Overfield Server", MB_OK); return; }
    wchar_t who[120]; if (p) swprintf(who, 120, L"%ls (UID %d)", p->name, p->label);
    switch (a) {
    case B_CONNECT: do_connect(); break;
    case B_HOSTING: do_hosting(); break;
    case B_IMPORTS: do_imports(); break;
    case B_MOVE: do_move(); break;
    case B_PACKAGE: do_package(); break;
    case B_SHARE: do_share(); break;
    case B_SETUP: do_wizard(); break;
    case B_PUSH: do_push(); break;
    case B_DELETED: do_deleted_lib(); break;
    case A_RESETPW: {
        const wchar_t *lab[] = {L"New password (4+ characters)"};
        if (!ask(L"Reset password", who, 1, lab, NULL, 0)) return;
        snprintf(b, sizeof b, "resetpw\npid=%d", p->pid); put_kv(b, sizeof b, "password", g_dlg_out[0]);
        r = act(b, &ok); result(L"Reset password", r, ok); break; }
    case A_CLEARPW:
        if (MessageBoxW(g_win, L"Remove this player's password? The next password they log in with becomes their new one.", who, MB_YESNO | MB_ICONQUESTION) != IDYES) return;
        snprintf(b, sizeof b, "clearpw\npid=%d", p->pid); r = act(b, &ok); result(L"Clear password", r, ok); break;
    case A_RENAME: {
        const wchar_t *lab[] = {L"New name (1-24 characters)"}; const wchar_t *init[] = {p->name};
        if (!ask(L"Rename", who, 1, lab, init, 0)) return;
        snprintf(b, sizeof b, "rename\npid=%d", p->pid); put_kv(b, sizeof b, "name", g_dlg_out[0]);
        r = act(b, &ok); result(L"Rename", r, ok); break; }
    case A_GM: {
        const wchar_t *lab[] = {L"Command  (examples: /all outfits   /all furniture 99   /all everything   /currency 100000   /level 50   /give 102 1000   /char 101001)"};
        const wchar_t *init[] = {L"/all outfits"};
        if (!p->online) { MessageBoxW(g_win, L"The player must be online for GM commands.", who, MB_OK); return; }
        if (!ask(L"GM commands", who, 1, lab, init, 0)) return;
        snprintf(b, sizeof b, "gm\npid=%d", p->pid); put_kv(b, sizeof b, "cmd", g_dlg_out[0]);
        r = act(b, &ok); result(L"GM commands", r, ok); break; }
    case A_MAIL: case B_MAILALL: {
        const wchar_t *lab[] = {L"Title", L"Items (optional: itemId:count, itemId:count)", L"Message"};
        const wchar_t *init[] = {L"", L"", L""};
        if (!ask(a == B_MAILALL ? L"Mail everyone" : L"Send mail", a == B_MAILALL ? L"Every account on this server gets this mail." : who, 3, lab, init, 2)) return;
        if (a == B_MAILALL) snprintf(b, sizeof b, "mail\nto=all"); else snprintf(b, sizeof b, "mail\npid=%d", p->pid);
        put_kv(b, sizeof b, "title", g_dlg_out[0]); put_kv(b, sizeof b, "items", g_dlg_out[1]); put_kv(b, sizeof b, "content", g_dlg_out[2]);
        r = act(b, &ok); result(L"Mail", r, ok); break; }
    case A_CHAT:
        snprintf(b, sizeof b, "chatlog\npid=%d", p->pid); r = act(b, &ok); show_text(L"Chat log", r); free(r); break;
    case A_KICK:
        if (MessageBoxW(g_win, L"Disconnect this player now?", who, MB_YESNO | MB_ICONQUESTION) != IDYES) return;
        snprintf(b, sizeof b, "kick\npid=%d", p->pid); r = act(b, &ok); result(L"Kick", r, ok); break;
    case A_BAN:
        if (!p->banned && MessageBoxW(g_win, L"Ban this player? They are disconnected and can't log in until unbanned.", who, MB_YESNO | MB_ICONWARNING) != IDYES) return;
        snprintf(b, sizeof b, "%s\npid=%d", p->banned ? "unban" : "ban", p->pid); r = act(b, &ok); result(p->banned ? L"Unban" : L"Ban", r, ok); break;
    case A_MUTE:
        snprintf(b, sizeof b, "%s\npid=%d", p->muted ? "unmute" : "mute", p->pid); r = act(b, &ok); result(p->muted ? L"Unmute" : L"Mute", r, ok); break;
    case A_RECLAIM: {
        const wchar_t *lab[] = {L"Their official player id (from a friend's backup or an old screenshot)"};
        if (p->official) { MessageBoxW(g_win, L"This account came from an official backup already.", who, MB_OK); return; }
        if (!ask(L"Reclaim old ID", L"For a player who never backed up: their new account takes their old official id, so friends who imported see them again. Progress stays as it is now.", 1, lab, NULL, 0)) return;
        char idu[64]; WideCharToMultiByte(CP_UTF8, 0, g_dlg_out[0], -1, idu, sizeof idu, NULL, NULL);
        snprintf(b, sizeof b, "reclaim\npid=%d\nofficial=%s", p->pid, idu); r = act(b, &ok); result(L"Reclaim old ID", r, ok); break; }
    case A_ASSIGN: {
        const wchar_t *lab[] = {L"New ID (the UID shown in game; any number no one else has)"};
        if (!ask(L"Assign ID", L"The player must be logged out. Their friends, friend requests and private chats on this server move to the new ID.", 1, lab, NULL, 0)) return;
        char idu[64]; WideCharToMultiByte(CP_UTF8, 0, g_dlg_out[0], -1, idu, sizeof idu, NULL, NULL);
        snprintf(b, sizeof b, "assignid\npid=%d\nnew=%s", p->pid, idu); r = act(b, &ok); result(L"Assign ID", r, ok); break; }
    case A_DELETE:
        if (MessageBoxW(g_win, L"Delete this player? Their character is removed from the server and from everyone's friend list. Logging in with the same account again makes a fresh character.\n\nThe save is kept in save\\deleted in case you need it back.", who, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
        snprintf(b, sizeof b, "delete\npid=%d", p->pid); r = act(b, &ok); result(L"Delete player", r, ok); break;
    case B_IMPORT: {
        wchar_t fn[MAX_PATH] = L""; OPENFILENAMEW of = {0}; of.lStructSize = sizeof of; of.hwndOwner = g_win;
        of.lpstrFilter = L"OverField backup (*.rzsave)\0*.rzsave\0All files\0*.*\0"; of.lpstrFile = fn; of.nMaxFile = MAX_PATH; of.Flags = OFN_FILEMUSTEXIST;
        if (!GetOpenFileNameW(&of)) return;
        const wchar_t *lab[] = {L"Log-in name for this account"};
        if (!ask(L"Import backup", L"The player logs in with this name (and sets a password at first log-in).", 1, lab, NULL, 0)) return;
        /* the importer runs in the server: hand it the file */
        HANDLE f = CreateFileW(fn, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (f == INVALID_HANDLE_VALUE) { MessageBoxW(g_win, L"Couldn't open that file.", L"Import", MB_OK); return; }
        DWORD sz = GetFileSize(f, NULL), got = 0; char *data = (char *)malloc(sz + 1); ReadFile(f, data, sz, &got, NULL); CloseHandle(f);
        char nm[200]; WideCharToMultiByte(CP_UTF8, 0, g_dlg_out[0], -1, nm, sizeof nm, NULL, NULL);
        char path[300]; snprintf(path, sizeof path, "/rozefield/import?name=");
        for (char *c = nm; *c; c++) { char t[4]; if (isalnum((unsigned char)*c)) { t[0] = *c; t[1] = 0; } else snprintf(t, 4, "%%%02X", (unsigned char)*c); strcat(path, t); }
        char *out; int okh = http("POST", path, data, (int)got, &out); free(data);
        wchar_t w[600]; if (okh) MultiByteToWideChar(CP_UTF8, 0, out, -1, w, 600); else wcscpy(w, L"The server didn't answer.");
        MessageBoxW(g_win, w, L"Import backup", MB_OK); free(out); break; }
    }
    InvalidateRect(g_win, NULL, FALSE);
}

/* ---------------------------------------------------------------- log view */
static int line_matches(const wchar_t *l) {
    wchar_t q[128]; GetWindowTextW(g_search, q, 128);
    if (q[0] && !wcsstr(l, q)) {   /* case-insensitive contains */
        wchar_t a[1200], b[128]; wcsncpy(a, l, 1199); a[1199] = 0; wcsncpy(b, q, 127); b[127] = 0; _wcslwr(a); _wcslwr(b);
        if (!wcsstr(a, b)) return 0;
    }
    switch (g_filter) {
    case 1: return wcsstr(l, L"login") || wcsstr(l, L"gate connection") || wcsstr(l, L"logged in") || wcsstr(l, L"imported");
    case 2: return wcsstr(l, L"WARNING") || wcsstr(l, L"ERROR") || wcsstr(l, L"Traceback") || wcsstr(l, L"failed") || wcsstr(l, L"refused") || wcsstr(l, L"rror");
    case 3: return wcsstr(l, L"[bug]") || wcsstr(l, L"[feature]");
    case 4: return wcsstr(l, L"[chat]") != NULL;
    case 5: return wcsstr(l, L"[admin]") || wcsstr(l, L"[panel]");
    case 6: return wcsstr(l, L"HTTP ") != NULL;
    case F_PLAYER: {   /* the selected player's own lines: the server tags them [Name] */
        struct pl *p = (g_sel >= 0 && g_sel < g_npl) ? &g_pl[g_sel] : NULL;
        if (!p) return 0;
        wchar_t tag[80]; swprintf(tag, 80, L"[%ls]", p->name);
        wchar_t num[24]; swprintf(num, 24, L"%d", p->pid);
        return wcsstr(l, tag) || wcsstr(l, num) || (wcsstr(l, L"[chat]") && wcsstr(l, p->name)); }
    }
    return 1;
}
/* colour by kind: errors red, admin green, logins yellow, a player's own lines blue */
enum { K_OTHER, K_ERR, K_ADMIN, K_LOGIN, K_PLAYER, K_BUG };
static int line_kind(const wchar_t *l) {
    if (wcsstr(l, L"[bug]") || wcsstr(l, L"[feature]")) return K_BUG;
    if (wcsstr(l, L"WARNING") || wcsstr(l, L"ERROR") || wcsstr(l, L"Traceback") || wcsstr(l, L"failed") || wcsstr(l, L"refused") || wcsstr(l, L"rror")) return K_ERR;
    if (wcsstr(l, L"[admin]") || wcsstr(l, L"[panel]")) return K_ADMIN;
    if (wcsstr(l, L" HTTP ")) return wcsstr(l, L"/rozefield/login") || wcsstr(l, L"/rozefield/register") ? K_LOGIN : K_OTHER;
    if (wcsstr(l, L"login") || wcsstr(l, L"gate connection") || wcsstr(l, L"logged in") || wcsstr(l, L"imported") || wcsstr(l, L"/rozefield/register")) return K_LOGIN;
    const wchar_t *b = wcschr(l, L' ');   /* "HH:MM:SS [Name] <- ..." */
    if (b && b[1] == L'[' || wcsstr(l, L"[chat]")) return K_PLAYER;
    return K_OTHER;
}
static void rtf_put(char **t, size_t *len, size_t *cap, const char *s) {
    size_t n = strlen(s); if (*len + n + 1 >= *cap) { *cap = (*len + n + 1) * 2; *t = (char *)realloc(*t, *cap); }
    memcpy(*t + *len, s, n + 1); *len += n;
}
static void rebuild_log(void) {
    EnterCriticalSection(&g_cs);
    size_t rcap = 1 << 17, rlen = 0; char *rtf = (char *)malloc(rcap); rtf[0] = 0;
    { char hd[600]; int n = snprintf(hd, sizeof hd, "{\\rtf1\\ansi\\deff0{\\fonttbl{\\f0 Cascadia Mono;}}{\\colortbl;");
      for (int k = 0; k < 6; k++) n += snprintf(hd + n, sizeof hd - n, "\\red%d\\green%d\\blue%d;", GetRValue(g_t.log[k]), GetGValue(g_t.log[k]), GetBValue(g_t.log[k]));
      snprintf(hd + n, sizeof hd - n, "}\\f0\\fs18\\sa60 "); rtf_put(&rtf, &rlen, &rcap, hd); }
    size_t cap = 1 << 16, len = 0; wchar_t *t = (wchar_t *)malloc(cap * sizeof(wchar_t)); t[0] = 0;
    int from = g_nlines > 1500 ? g_nlines - 1500 : 0;
    for (int i = from; i < g_nlines; i++) {
        if (!line_matches(g_lines[i])) continue;
        { char c[16]; snprintf(c, sizeof c, "\\cf%d ", 1 + line_kind(g_lines[i])); rtf_put(&rtf, &rlen, &rcap, c);
          for (const wchar_t *q = g_lines[i]; *q; q++) {
              char e[16];
              if (*q == L'\\' || *q == L'{' || *q == L'}') snprintf(e, sizeof e, "\\%c", (char)*q);
              else if (*q < 128) { e[0] = (char)*q; e[1] = 0; }
              else snprintf(e, sizeof e, "\\u%d?", (int)(short)*q);
              rtf_put(&rtf, &rlen, &rcap, e);
          }
          rtf_put(&rtf, &rlen, &rcap, "\\par "); }
        size_t n = wcslen(g_lines[i]);
        if (len + n + 3 >= cap) { cap = (len + n + 3) * 2; t = (wchar_t *)realloc(t, cap * sizeof(wchar_t)); }
        memcpy(t + len, g_lines[i], n * sizeof(wchar_t)); len += n; t[len++] = L'\r'; t[len++] = L'\n'; t[len] = 0;
    }
    g_lines_dirty = 0;
    LeaveCriticalSection(&g_cs);
    SCROLLINFO si = {sizeof si, SIF_ALL}; GetScrollInfo(g_logv, SB_VERT, &si);
    int at_end = g_follow || si.nMax <= 0 || si.nPos + (int)si.nPage >= si.nMax - 2;
    int first = (int)SendMessageW(g_logv, EM_GETFIRSTVISIBLELINE, 0, 0);
    SendMessageW(g_logv, WM_SETREDRAW, FALSE, 0);
    rtf_put(&rtf, &rlen, &rcap, "}");
    SETTEXTEX stx = {ST_DEFAULT, CP_ACP}; SendMessageW(g_logv, EM_SETTEXTEX, (WPARAM)&stx, (LPARAM)rtf); free(rtf);
    len = (size_t)GetWindowTextLengthW(g_logv);
    if (at_end) { SendMessageW(g_logv, EM_SETSEL, (WPARAM)len, (LPARAM)len); SendMessageW(g_logv, EM_SCROLLCARET, 0, 0); }
    else SendMessageW(g_logv, EM_LINESCROLL, 0, first);   /* the reader scrolled up: stay where they are */
    SendMessageW(g_logv, WM_SETREDRAW, TRUE, 0);
    if (at_end) SendMessageW(g_logv, WM_VSCROLL, SB_BOTTOM, 0);
    g_follow = 0;
    InvalidateRect(g_logv, NULL, TRUE);
    free(t);
}

/* ---------------------------------------------------------------- painting */
static int g_dpi = 96;
#define S(x) MulDiv((x), g_dpi, 96)
static HFONT m_title, m_h, m_body, m_small, m_icon, m_cap, m_mono;   /* main window fonts (scaled to the screen) */

static void fill(HDC dc, RECT r, COLORREF c, int rad) {
    HBRUSH b = CreateSolidBrush(c); HRGN g = rad ? CreateRoundRectRgn(r.left, r.top, r.right + 1, r.bottom + 1, rad, rad) : CreateRectRgn(r.left, r.top, r.right, r.bottom);
    FillRgn(dc, g, b); DeleteObject(g); DeleteObject(b);
}
static void outline(HDC dc, RECT r, COLORREF c, int rad) {
    HPEN p = CreatePen(PS_SOLID, 1, c); HGDIOBJ o = SelectObject(dc, p), ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    RoundRect(dc, r.left, r.top, r.right, r.bottom, rad, rad); SelectObject(dc, o); SelectObject(dc, ob); DeleteObject(p);
}
static void txt(HDC dc, HFONT f, COLORREF c, RECT r, const wchar_t *s, UINT fmt) {
    SelectObject(dc, f); SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT); DrawTextW(dc, s, -1, &r, fmt | DT_NOPREFIX);
}
static int text_w(HDC dc, HFONT f, const wchar_t *s) { SIZE z; SelectObject(dc, f); GetTextExtentPoint32W(dc, s, (int)wcslen(s), &z); return z.cx; }
static void dot(HDC dc, int cx, int cy, int r, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c); HPEN p = CreatePen(PS_SOLID, 1, c); HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
    Ellipse(dc, cx - r, cy - r, cx + r + 1, cy + r + 1); SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p);
}
static void card(HDC dc, RECT r) { fill(dc, r, C_PANEL, S(14)); outline(dc, r, C_LINE, S(14)); }
/* kind 0 = normal, 1 = primary, 2 = danger */
static void button(HDC dc, RECT r, int kind, int hover, int enabled, const wchar_t *icon, const wchar_t *label) {
    int rad = S(10);
    COLORREF tc;
    if (kind == 1 && enabled) { fill(dc, r, hover ? g_t.acch : C_ACC, rad); tc = RGB(255, 255, 255); }
    else {
        fill(dc, r, hover && enabled ? g_t.accsoft : C_TILE, rad);
        tc = !enabled ? g_t.dis : kind == 2 ? C_BAD : C_TXT;
    }
    if (icon) {
        HDC sdc = GetDC(NULL); int w1 = text_w(sdc, m_icon, icon), w2 = text_w(sdc, m_body, label); ReleaseDC(NULL, sdc);
        int x = (r.left + r.right - (w1 + S(8) + w2)) / 2; if (x < r.left + S(8)) x = r.left + S(8);
        RECT ri = {x, r.top, x + w1 + 2, r.bottom}; txt(dc, m_icon, tc, ri, icon, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        RECT rt = {x + w1 + S(8), r.top, r.right - S(6), r.bottom}; txt(dc, m_body, tc, rt, label, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else txt(dc, m_body, tc, r, label, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}
static void fmt_bytes(long long v, wchar_t *o, int per_sec) {
    const wchar_t *u = per_sec ? L"/s" : L"";
    if (v < 1024) swprintf(o, 40, L"%lld B%ls", v, u);
    else if (v < 1024 * 1024) swprintf(o, 40, L"%.1f KB%ls", v / 1024.0, u);
    else if (v < 1024LL * 1024 * 1024) swprintf(o, 40, L"%.1f MB%ls", v / 1048576.0, u);
    else swprintf(o, 40, L"%.2f GB%ls", v / 1073741824.0, u);
}

/* ---------------------------------------------------------------- theme */
static int windows_dark(void) {
    DWORD v = 1, sz = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme",
                     RRF_RT_REG_DWORD, NULL, &v, &sz) != ERROR_SUCCESS) return 0;
    return v == 0;
}
typedef HRESULT (WINAPI *dwm_set_t)(HWND, DWORD, LPCVOID, DWORD);
typedef HRESULT (WINAPI *set_theme_t)(HWND, LPCWSTR, LPCWSTR);
static dwm_set_t p_dwm_set; static set_theme_t p_set_theme;
static void dark_frame(HWND h) {   /* title bar of dialogs and message boxes follows the theme */
    if (!p_dwm_set) return;
    BOOL d = g_dark; p_dwm_set(h, 20, &d, sizeof d); p_dwm_set(h, 19, &d, sizeof d);
}
static void dark_control(HWND h) {
    if (!p_set_theme) return;
    wchar_t c[32]; GetClassNameW(h, c, 32);
    const wchar_t *th = !g_dark ? L"Explorer" : !_wcsicmp(c, L"Edit") || !_wcsicmp(c, L"ComboBox") ? L"DarkMode_CFD" : L"DarkMode_Explorer";
    if (!_wcsicmp(c, L"Button") || !_wcsicmp(c, L"ScrollBar") || !_wcsicmp(c, L"ListBox") || !_wcsicmp(c, L"Edit") || !_wcsicmp(c, L"ComboBox")
        || !_wcsicmp(c, L"SysListView32") || !_wcsicmp(c, L"RICHEDIT50W")) p_set_theme(h, th, NULL);
}
static HHOOK g_cbt;
static LRESULT CALLBACK cbt_hook(int code, WPARAM w, LPARAM l) {
    if (code == HCBT_ACTIVATE) dark_frame((HWND)w);
    else if (code == HCBT_CREATEWND) { CBT_CREATEWNDW *c = (CBT_CREATEWNDW *)l; if (c->lpcs->style & WS_CHILD) dark_control((HWND)w); }
    return CallNextHookEx(g_cbt, code, w, l);
}
static BOOL CALLBACK retheme_child(HWND h, LPARAM l) { (void)l; dark_control(h); InvalidateRect(h, NULL, TRUE); return TRUE; }
static void rebuild_log(void);
static void apply_theme(void) {
    g_dark = g_theme_mode == 2 || (g_theme_mode == 0 && windows_dark());
    g_t = g_dark ? TH_DARK : TH_LIGHT;
    if (br_panel) DeleteObject(br_panel); if (br_field) DeleteObject(br_field);
    br_panel = CreateSolidBrush(C_PANEL); br_field = CreateSolidBrush(C_FIELD);
    if (g_win) {
        dark_frame(g_win);
        EnumChildWindows(g_win, retheme_child, 0);
        if (g_logv) { SendMessageW(g_logv, EM_SETBKGNDCOLOR, 0, C_PANEL); g_follow = 1; rebuild_log(); }
        InvalidateRect(g_win, NULL, TRUE);
    }
}
static const wchar_t *THEME_NAME[] = {L"Auto", L"Light", L"Dark"};

/* ---------------------------------------------------------------- layout */
static int g_cw = WW, g_ch = WH;            /* client size */
static int g_top, g_foot, g_sb;             /* top bar, footer, sidebar sizes */
static RECT g_pp, g_pc, g_lc, g_trend;      /* players card, player card, log card, footer sparkline */
static int g_act_cols;
struct nav { int id; const wchar_t *icon, *label; int need_up; RECT r; };
static struct nav NAV[] = {
    {B_SHARE, L"\xE72D", L"Share", 1}, {B_HOSTING, L"\xE774", L"Hosting", 1}, {B_IMPORTS, L"\xE8B5", L"Imports", 1},
    {B_MOVE, L"\xE8DE", L"Move server", 1}, {B_PACKAGE, L"\xE7B8", L"Game package", 1},
#ifdef MASTER
    {B_MASTER, L"\xE968", L"My servers", 0},
#endif
    {B_PUSH, L"\xE898", L"Push update", 0}, {B_BUGS, L"\xEBE8", L"Bug reports", 0}, {B_SETUP, L"\xE713", L"Setup", 0}, {B_SAVEDIR, L"\xE8B7", L"Save folder", 0}, {B_LOGFILE, L"\xE8A5", L"Log file", 0},
};
#define NNAV ((int)(sizeof NAV / sizeof NAV[0]))
#define NAV_SERVER 5   /* the first 5 are server pages, the rest tools */
static RECT g_navh[2];
static void hz_add(RECT r, int id) { if (g_nhz < 64) { g_hz[g_nhz].r = r; g_hz[g_nhz].id = id; g_nhz++; } }

static void layout(void) {
    RECT cr; GetClientRect(g_win, &cr); g_cw = cr.right; g_ch = cr.bottom;
    int W = g_cw, H = g_ch, pad = S(16), gap = S(12);
    g_top = S(64); g_foot = S(34); g_sb = S(208); g_nhz = 0;
    /* top bar: window buttons at the right edge, then server controls */
    int bw = S(46), bh = S(36);
    r_close = (RECT){W - bw, 0, W, bh}; r_max = (RECT){W - 2 * bw, 0, W - bw, bh}; r_min = (RECT){W - 3 * bw, 0, W - 2 * bw, bh};
    int y0 = (g_top - S(36)) / 2 + S(2), y1 = y0 + S(36), x = W - 3 * bw - pad;
    r_restart = (RECT){x - S(104), y0, x, y1}; x -= S(104) + S(8);
    r_stop = (RECT){x - S(84), y0, x, y1}; x -= S(84) + S(8);
    r_start = (RECT){x - S(96), y0, x, y1}; x -= S(96) + S(16);
    r_theme = (RECT){x - S(104), y0, x, y1};
    hz_add(r_close, B_CLOSE); hz_add(r_max, B_MAX); hz_add(r_min, B_MIN); hz_add(r_restart, B_RESTART); hz_add(r_stop, B_STOP);
    hz_add(r_start, B_START); hz_add(r_theme, B_THEME);
    /* sidebar */
    int y = g_top + S(14), ih = S(36);
    for (int i = 0; i < NNAV; i++) {
        if (i == 0 || i == NAV_SERVER) { g_navh[i ? 1 : 0] = (RECT){S(22), y, g_sb - S(12), y + S(24)}; y += S(26); }
        NAV[i].r = (RECT){S(10), y, g_sb - S(10), y + ih}; hz_add(NAV[i].r, NAV[i].id); y += ih + S(2);
        if (i == NAV_SERVER - 1) y += S(10);
    }
    /* main area */
    int X = g_sb + pad, Y = g_top + pad, R = W - pad, B = H - g_foot - gap;
    int brow = B - S(38);
    r_import = (RECT){X, brow, X + S(150), B}; r_mailall = (RECT){X + S(160), brow, X + S(310), B};
    r_connect = (RECT){X + S(320), brow, X + S(540), B};
    hz_add(r_import, B_IMPORT); hz_add(r_mailall, B_MAILALL); hz_add(r_connect, B_CONNECT);
    int mainB = brow - gap;
    int uh = (mainB - Y) * 46 / 100; if (uh < S(268)) uh = S(268);
    int pw = (R - X) * 42 / 100; if (pw < S(370)) pw = S(370);
    g_pc = (RECT){R - pw, Y, R, Y + uh};
    g_pp = (RECT){X, Y, R - pw - gap, Y + uh};
    g_lc = (RECT){X, Y + uh + gap, R, mainB};
    /* players card */
    r_deleted = (RECT){g_pp.right - S(12) - S(84), g_pp.top + S(12), g_pp.right - S(12), g_pp.top + S(42)}; hz_add(r_deleted, B_DELETED);
    int fw = (r_deleted.left - S(8)) - (g_pp.left + S(130)); if (fw > S(240)) fw = S(240);
    if (g_find) MoveWindow(g_find, r_deleted.left - S(8) - fw, g_pp.top + S(13), fw, S(28), TRUE);
    if (g_list) MoveWindow(g_list, g_pp.left + S(8), g_pp.top + S(52), g_pp.right - g_pp.left - S(16), g_pp.bottom - g_pp.top - S(60), TRUE);
    /* player card: 12 actions in a grid */
    g_act_cols = 3;
    int ax = g_pc.left + S(14), aw = (g_pc.right - g_pc.left - S(28) - (g_act_cols - 1) * S(8)) / g_act_cols, ay = g_pc.top + S(80);
    int ah = S(34), avail = g_pc.bottom - S(12) - ay, rows = (12 + g_act_cols - 1) / g_act_cols;
    if (rows * (ah + S(8)) - S(8) > avail) ah = (avail + S(8)) / rows - S(8);
    for (int i = 0; i < 12; i++) {
        int c = i % g_act_cols, rw = i / g_act_cols;
        r_act[i] = (RECT){ax + c * (aw + S(8)), ay + rw * (ah + S(8)), ax + c * (aw + S(8)) + aw, ay + rw * (ah + S(8)) + ah};
        hz_add(r_act[i], A_FIRST + i);
    }
    /* log card: title + search, then filter chips, then the log */
    int sw = S(220); if (sw > (g_lc.right - g_lc.left) / 3) sw = (g_lc.right - g_lc.left) / 3;
    if (g_search) MoveWindow(g_search, g_lc.right - S(14) - sw, g_lc.top + S(13), sw, S(28), TRUE);
    HDC sdc = GetDC(NULL); int fx = g_lc.left + S(14), fy = g_lc.top + S(50);
    for (int i = 0; i < NFILT; i++) {
        int w = text_w(sdc, m_small, FILTERS[i]) + S(26);
        r_filt[i] = (RECT){fx, fy, fx + w, fy + S(28)}; hz_add(r_filt[i], F_FIRST + i); fx += w + S(6);
    }
    ReleaseDC(NULL, sdc);
    if (g_logv) MoveWindow(g_logv, g_lc.left + S(12), g_lc.top + S(88), g_lc.right - g_lc.left - S(20), g_lc.bottom - g_lc.top - S(98), TRUE);
    g_trend = (RECT){W - S(16) - S(140), H - g_foot + S(8), W - S(16), H - S(8)};
}

/* ---------------------------------------------------------------- paint */
static void paint(HWND h) {
    PAINTSTRUCT ps; HDC wdc = BeginPaint(h, &ps);
    int W = g_cw, H = g_ch;
    HDC dc = CreateCompatibleDC(wdc); HBITMAP bb = CreateCompatibleBitmap(wdc, W, H); HGDIOBJ ob = SelectObject(dc, bb);
    RECT all = {0, 0, W, H}; fill(dc, all, C_INK, 0);
    struct pl *p = sel();
    int online = 0; for (int i = 0; i < g_npl; i++) online += g_pl[i].online;

    /* top bar */
    RECT top = {0, 0, W, g_top}; fill(dc, top, C_PANEL, 0); { RECT ln = {0, g_top - 1, W, g_top}; fill(dc, ln, C_LINE, 0); }
    dot(dc, S(32), g_top / 2, S(16), C_ACC);
    { RECT rl = {S(16), 0, S(48), g_top}; txt(dc, m_h, RGB(255, 255, 255), rl, L"O", DT_CENTER | DT_VCENTER | DT_SINGLELINE); }
    { RECT rn0 = {S(58), g_top / 2 - S(20), g_sb + S(40), g_top / 2 + S(2)}; txt(dc, m_title, C_TXT, rn0, APPNAME, DT_LEFT | DT_BOTTOM | DT_SINGLELINE);
      RECT rn1 = {S(58), g_top / 2 + S(2), g_sb + S(40), g_top / 2 + S(20)}; txt(dc, m_small, C_MUTE, rn1, L"by RozenCrimsonvale", DT_LEFT | DT_TOP | DT_SINGLELINE); }
    {   /* status chip */
        wchar_t st[480];
        if (g_up) swprintf(st, 160, L"Running  \x00B7  %d online  \x00B7  %d accounts%ls", online, g_npl, g_proc ? L"" : L"  \x00B7  started outside this window");
        else wcscpy(st, g_starting ? L"Starting\x2026" : g_remote ? L"Not reachable" : L"Stopped");
        if (g_remote) { wchar_t c[300]; swprintf(c, 300, L"  \x00B7  %hs", g_host); wcscat(st, c); }
        int x0 = g_sb + S(56), maxw = r_theme.left - S(16) - x0;
        HDC sdc = GetDC(NULL); int tw = text_w(sdc, m_small, st) + S(40); ReleaseDC(NULL, sdc); if (tw > maxw) tw = maxw;
        if (tw > S(60)) {
            COLORREF c = g_up ? C_OK : g_starting ? C_WARN : C_BAD;
            RECT ch = {x0, g_top / 2 - S(15), x0 + tw, g_top / 2 + S(15)}; fill(dc, ch, C_TILE, S(30));
            dot(dc, ch.left + S(16), g_top / 2, S(5), c);
            RECT rt = {ch.left + S(28), ch.top, ch.right - S(10), ch.bottom}; txt(dc, m_small, g_up ? C_TXT : C_MUTE, rt, st, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }
    { wchar_t tl[40]; swprintf(tl, 40, L"%ls", THEME_NAME[g_theme_mode]); button(dc, r_theme, 0, g_hover == B_THEME, 1, g_dark ? L"\xE708" : L"\xE706", tl); }
    button(dc, r_start, 1, g_hover == B_START, !g_up && !g_starting && !g_remote, L"\xE768", L"Start");
    button(dc, r_stop, 2, g_hover == B_STOP, g_up, L"\xE71A", L"Stop");
    button(dc, r_restart, 0, g_hover == B_RESTART, g_up, L"\xE72C", L"Restart");
    {   /* window buttons */
        if (g_hover == B_CLOSE) fill(dc, r_close, RGB(196, 43, 28), 0);
        if (g_hover == B_MAX) fill(dc, r_max, C_TILE, 0);
        if (g_hover == B_MIN) fill(dc, r_min, C_TILE, 0);
        txt(dc, m_cap, g_hover == B_CLOSE ? RGB(255, 255, 255) : C_TXT, r_close, L"\xE8BB", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        txt(dc, m_cap, C_TXT, r_max, IsZoomed(h) ? L"\xE923" : L"\xE922", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        txt(dc, m_cap, C_TXT, r_min, L"\xE921", DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    /* sidebar */
    RECT rail = {0, g_top, g_sb, H - g_foot}; fill(dc, rail, C_PANEL, 0); { RECT ln = {g_sb - 1, g_top, g_sb, H - g_foot}; fill(dc, ln, C_LINE, 0); }
    txt(dc, m_small, C_MUTE, g_navh[0], L"Server", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    txt(dc, m_small, C_MUTE, g_navh[1], L"Tools", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    for (int i = 0; i < NNAV; i++) {
        int en = !NAV[i].need_up || g_up; RECT r = NAV[i].r;
        if (en && g_hover == NAV[i].id) fill(dc, r, g_t.accsoft, S(10));
        COLORREF c = !en ? g_t.dis : C_TXT, ic = !en ? g_t.dis : NAV[i].id == B_SHARE || NAV[i].id == B_MASTER ? C_ACC : C_MUTE;
        RECT ri = {r.left + S(12), r.top, r.left + S(36), r.bottom}; txt(dc, m_icon, ic, ri, NAV[i].icon, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        RECT rt = {r.left + S(42), r.top, r.right - S(6), r.bottom}; txt(dc, m_body, c, rt, NAV[i].label, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    /* players card */
    card(dc, g_pp);
    { wchar_t t[60]; swprintf(t, 60, L"Players (%d)", g_npl); RECT r = {g_pp.left + S(16), g_pp.top + S(10), g_pp.left + S(200), g_pp.top + S(44)};
      txt(dc, m_h, C_TXT, r, t, DT_LEFT | DT_VCENTER | DT_SINGLELINE); }
    button(dc, r_deleted, 0, g_hover == B_DELETED, g_up, NULL, L"Deleted");

    /* selected player card */
    card(dc, g_pc);
    if (!p) {
        RECT r = {g_pc.left + S(16), g_pc.top + S(14), g_pc.right - S(16), g_pc.top + S(44)}; txt(dc, m_h, C_TXT, r, L"No player chosen", DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        RECT r2 = {g_pc.left + S(16), g_pc.top + S(44), g_pc.right - S(16), g_pc.top + S(70)}; txt(dc, m_small, C_MUTE, r2, L"Choose a player in the list to manage them.", DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else {
        dot(dc, g_pc.left + S(22), g_pc.top + S(29), S(5), p->banned ? C_BAD : p->online ? C_OK : g_t.dis);
        RECT r = {g_pc.left + S(36), g_pc.top + S(12), g_pc.right - S(16), g_pc.top + S(46)}; txt(dc, m_h, p->banned ? C_BAD : C_TXT, r, p->name, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        wchar_t sub[300]; swprintf(sub, 300, L"UID %d  \x00B7  Lv %d  \x00B7  %ls%ls%ls%ls%ls", p->label, p->level, p->banned ? L"banned" : p->online ? L"online" : L"offline",
                                   p->muted ? L"  \x00B7  muted" : L"", !p->pw ? L"  \x00B7  no password" : L"", p->official ? L"  \x00B7  imported" : L"", L"");
        for (int i = 0; i < t_npl; i++) if (!wcscmp(t_pl[i].name, p->name)) {
            wchar_t a[40], b[40], m[120]; fmt_bytes(t_pl[i].down, a, 1); fmt_bytes(t_pl[i].up, b, 1);
            swprintf(m, 120, L"  \x00B7  %ls \x2193  %ls \x2191", a, b); wcscat(sub, m); break; }
        RECT r2 = {g_pc.left + S(16), g_pc.top + S(44), g_pc.right - S(16), g_pc.top + S(70)}; txt(dc, m_small, C_MUTE, r2, sub, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    static const wchar_t *ICONS[] = {L"\xE192", L"\xE785", L"\xE70F", L"\xE756", L"\xE715", L"\xE8BD", L"\xE7E8", L"\xE733", L"\xE74F", L"\xE77B", L"\xE8AC", L"\xE74D"};
    for (int i = 0; i < 12; i++) {
        const wchar_t *lb = ACT_LABEL[i]; int danger = 0, en = p != NULL;
        if (i == A_BAN - A_FIRST) { lb = p && p->banned ? L"Unban" : L"Ban"; danger = 1; }
        if (i == A_MUTE - A_FIRST) lb = p && p->muted ? L"Unmute" : L"Mute";
        if (i == A_KICK - A_FIRST) { danger = 1; en = p && p->online; }
        if (i == A_GM - A_FIRST) en = p && p->online;
        if (i == A_RECLAIM - A_FIRST) en = p && !p->official;
        if (i == A_DELETE - A_FIRST) danger = 1;
        en = en && g_up;
        button(dc, r_act[i], danger ? 2 : 0, g_hover == A_FIRST + i, en, ICONS[i], lb);
    }

    /* live log card */
    card(dc, g_lc);
    { RECT r = {g_lc.left + S(16), g_lc.top + S(10), g_lc.left + S(140), g_lc.top + S(44)}; txt(dc, m_h, C_TXT, r, L"Live log", DT_LEFT | DT_VCENTER | DT_SINGLELINE); }
    for (int i = 0; i < NFILT; i++) {
        RECT r = r_filt[i];
        fill(dc, r, i == g_filter ? C_ACC : g_hover == F_FIRST + i ? g_t.accsoft : C_TILE, S(28));
        txt(dc, m_small, i == g_filter ? RGB(255, 255, 255) : C_TXT, r, FILTERS[i], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    {   /* colour key, right of the chips when there is room */
        const wchar_t *kl[] = {L"Login", L"Error", L"Bug", L"Admin", L"Player"}; int ki[] = {K_LOGIN, K_ERR, K_BUG, K_ADMIN, K_PLAYER};
        int x = g_lc.right - S(14) - 5 * S(66);
        if (x > r_filt[NFILT - 1].right + S(16))
            for (int i = 0; i < 5; i++, x += S(66)) {
                dot(dc, x + S(4), r_filt[0].top + S(14), S(4), g_t.log[ki[i]]);
                RECT r = {x + S(12), r_filt[0].top, x + S(66), r_filt[0].bottom}; txt(dc, m_small, g_t.log[ki[i]], r, kl[i], DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            }
    }

    /* players' quick actions under the cards */
    button(dc, r_import, 0, g_hover == B_IMPORT, g_up, L"\xE8B5", L"Import backup");
    button(dc, r_mailall, 0, g_hover == B_MAILALL, g_up, L"\xE715", L"Mail everyone");
    button(dc, r_connect, 0, g_hover == B_CONNECT, 1, L"\xE71B", g_remote ? L"Connected device\x2026" : L"Connect to a server\x2026");

    /* footer: traffic */
    RECT ft = {0, H - g_foot, W, H}; fill(dc, ft, C_PANEL, 0); { RECT ln = {0, H - g_foot, W, H - g_foot + 1}; fill(dc, ln, C_LINE, 0); }
    {
        wchar_t a[40], b[40], c2[40], d[40], m[300];
        fmt_bytes(t_down, a, 1); fmt_bytes(t_up, b, 1); fmt_bytes(t_today, c2, 0); fmt_bytes(t_dl, d, 1);
        swprintf(m, 300, L"Traffic   Down %ls   \x00B7   Up %ls   \x00B7   %lld msgs/s   \x00B7   Today %ls   \x00B7   Downloads %ls", a, b, t_msgs, c2, d);
        RECT r = {S(16), H - g_foot, g_trend.left - S(12), H}; txt(dc, m_small, C_MUTE, r, m, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        RECT gr = g_trend; fill(dc, gr, C_TILE, S(6));
        int mx = 1024; for (int i = 0; i < t_nhist; i++) { if (t_hist[i][0] > mx) mx = t_hist[i][0]; if (t_hist[i][1] > mx) mx = t_hist[i][1]; }
        for (int k = 1; k >= 0 && t_nhist > 1; k--) {
            HPEN pen = CreatePen(PS_SOLID, k ? 1 : S(2), k ? g_t.log[K_PLAYER] : C_ACC); HGDIOBJ o = SelectObject(dc, pen);
            for (int i = 0; i < t_nhist; i++) {
                int x = gr.left + S(3) + (gr.right - gr.left - S(6)) * i / (t_nhist - 1), y = gr.bottom - S(3) - (int)((long long)(gr.bottom - gr.top - S(6)) * t_hist[i][k] / mx);
                if (i) LineTo(dc, x, y); else MoveToEx(dc, x, y, NULL);
            }
            SelectObject(dc, o); DeleteObject(pen);
        }
    }

    BitBlt(wdc, 0, 0, W, H, dc, 0, 0, SRCCOPY);
    SelectObject(dc, ob); DeleteObject(bb); DeleteDC(dc); EndPaint(h, &ps);
}

static int hit(int x, int y) {
    POINT pt = {x, y};
    for (int i = 0; i < g_nhz; i++) if (PtInRect(&g_hz[i].r, pt)) return g_hz[i].id;
    return B_NONE;
}

/* ---------------------------------------------------------------- window size and theme settings */
static void save_ui(void) {
    char p[MAX_PATH], v[32]; conn_ini(p);
    WINDOWPLACEMENT wp = {sizeof wp}; GetWindowPlacement(g_win, &wp); RECT r = wp.rcNormalPosition;
    snprintf(v, 32, "%ld", r.left); WritePrivateProfileStringA("ui", "x", v, p);
    snprintf(v, 32, "%ld", r.top); WritePrivateProfileStringA("ui", "y", v, p);
    snprintf(v, 32, "%ld", r.right - r.left); WritePrivateProfileStringA("ui", "w", v, p);
    snprintf(v, 32, "%ld", r.bottom - r.top); WritePrivateProfileStringA("ui", "h", v, p);
    WritePrivateProfileStringA("ui", "max", IsZoomed(g_win) ? "1" : "0", p);
    snprintf(v, 32, "%d", g_theme_mode); WritePrivateProfileStringA("ui", "theme", v, p);
}

static void click(int b) {
    char p[MAX_PATH + 16];
    switch (b) {
    case B_CLOSE: PostMessageW(g_win, WM_CLOSE, 0, 0); return;
    case B_MIN: ShowWindow(g_win, SW_MINIMIZE); return;   /* to the taskbar like other apps; the tray icon also opens it */
    case B_MAX: ShowWindow(g_win, IsZoomed(g_win) ? SW_RESTORE : SW_MAXIMIZE); return;
    case B_THEME: g_theme_mode = (g_theme_mode + 1) % 3; apply_theme(); save_ui(); break;
    case B_CONNECT: do_action(B_CONNECT); break;
#ifdef MASTER
    case B_MASTER: master_click(); break;
#endif
    case B_START: if (!g_up && !g_starting && !g_remote) start_server(); break;
    case B_STOP: if (g_up && MessageBoxW(g_win, L"Stop the server? Everyone online is disconnected.", APPNAME, MB_YESNO | MB_ICONQUESTION) == IDYES) stop_server(); break;
    case B_RESTART: if (g_up) CloseHandle(CreateThread(NULL, 0, restart_thread, NULL, 0, NULL)); break;
    case B_SAVEDIR: snprintf(p, sizeof p, "%ssave\\accounts", g_dir); ShellExecuteA(NULL, "open", p, NULL, NULL, SW_SHOWNORMAL); break;
    case B_LOGFILE: {
        time_t now = time(NULL); struct tm tm; localtime_s(&tm, &now);
        snprintf(p, sizeof p, "%slogs\\server_%04d-%02d-%02d.log", g_dir, tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
        if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) snprintf(p, sizeof p, "%slogs", g_dir);
        ShellExecuteA(NULL, "open", p, NULL, NULL, SW_SHOWNORMAL); break; }
    case B_SETUP: case B_PUSH: do_action(b); break;
    case B_BUGS:   /* players send these with /bug in chat */
        snprintf(p, sizeof p, "%ssave\\bug_reports.log", g_dir);
        if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES)
            MessageBoxW(g_win, L"No bug reports yet.\n\nPlayers send one by typing  /bug <what happened>  or  /feature <idea>  in any chat. Reports show in the live log (Bugs filter) and are kept in save\\bug_reports.log.", APPNAME, MB_OK | MB_ICONINFORMATION);
        else ShellExecuteA(NULL, "open", p, NULL, NULL, SW_SHOWNORMAL);
        break;
    default:
        if (b >= F_FIRST && b < F_FIRST + NFILT) { g_filter = b - F_FIRST; g_follow = 1; rebuild_log(); }
        else if ((b >= A_FIRST && b < A_LAST) || b == B_IMPORT || b == B_MAILALL || (b >= B_HOSTING && b <= B_DELETED)) { if (g_up) do_action(b); }
    }
    InvalidateRect(g_win, NULL, FALSE);
}

static void fill_list(void) {
    static wchar_t lastq[64]; wchar_t q0[64]; GetWindowTextW(g_find, q0, 64);
    if (g_npl_new == g_npl && !memcmp(g_pl, g_pl_new, sizeof(struct pl) * g_npl) && !wcscmp(q0, lastq) && SendMessageW(g_list, LB_GETCOUNT, 0, 0) > 0) return;
    wcscpy(lastq, q0);
    int keep = g_sel >= 0 && g_sel < g_npl ? g_pl[g_sel].pid : -1;
    EnterCriticalSection(&g_cs);
    memcpy(g_pl, g_pl_new, sizeof(struct pl) * g_npl_new); g_npl = g_npl_new;
    LeaveCriticalSection(&g_cs);
    wchar_t q[64]; GetWindowTextW(g_find, q, 64); _wcslwr(q);
    SendMessageW(g_list, WM_SETREDRAW, FALSE, 0);
    int top = (int)SendMessageW(g_list, LB_GETTOPINDEX, 0, 0);
    SendMessageW(g_list, LB_RESETCONTENT, 0, 0);
    g_sel = -1;
    for (int i = 0; i < g_npl; i++) {
        wchar_t n[80]; wcsncpy(n, g_pl[i].name, 79); n[79] = 0; _wcslwr(n);
        wchar_t lab[24]; swprintf(lab, 24, L"%d", g_pl[i].label);
        if (q[0] && !wcsstr(n, q) && !wcsstr(lab, q)) continue;
        int idx = (int)SendMessageW(g_list, LB_ADDSTRING, 0, (LPARAM)L"");
        SendMessageW(g_list, LB_SETITEMDATA, idx, i);
        if (g_pl[i].pid == keep) { SendMessageW(g_list, LB_SETCURSEL, idx, 0); g_sel = i; }
    }
    SendMessageW(g_list, LB_SETTOPINDEX, top, 0);
    SendMessageW(g_list, WM_SETREDRAW, TRUE, 0); InvalidateRect(g_list, NULL, TRUE);
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (!g_win) g_win = h;   /* WM_SIZE etc. arrive inside CreateWindowEx, before it returns */
    switch (m) {
    case WM_PAINT: paint(h); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_NCCALCSIZE:
        if (w) {   /* no system frame: the whole window is client area (edges still resize, see WM_NCHITTEST) */
            if (IsZoomed(h)) {   /* a maximized window hangs over the screen edge by the frame size */
                NCCALCSIZE_PARAMS *np = (NCCALCSIZE_PARAMS *)l;
                int fx = GetSystemMetrics(SM_CXFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER), fy = GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
                np->rgrc[0].left += fx; np->rgrc[0].top += fy; np->rgrc[0].right -= fx; np->rgrc[0].bottom -= fy;
            }
            return 0;
        }
        break;
    case WM_GETMINMAXINFO: { MINMAXINFO *mi = (MINMAXINFO *)l; mi->ptMinTrackSize.x = S(960); mi->ptMinTrackSize.y = S(640); return 0; }
    case WM_SIZE: if (w != SIZE_MINIMIZED) { layout(); InvalidateRect(h, NULL, FALSE); } return 0;
    case WM_SETTINGCHANGE:
        if (g_theme_mode == 0 && l && !wcscmp((const wchar_t *)l, L"ImmersiveColorSet")) apply_theme();
        break;
    case WM_CTLCOLOREDIT: case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)w, (HWND)l == g_logv ? g_t.log[0] : C_TXT); SetBkColor((HDC)w, (HWND)l == g_logv ? C_PANEL : C_FIELD);
        return (LRESULT)((HWND)l == g_logv ? br_panel : br_field);
    case WM_CTLCOLORLISTBOX: SetBkColor((HDC)w, C_PANEL); return (LRESULT)br_panel;
    case WM_MEASUREITEM: ((MEASUREITEMSTRUCT *)l)->itemHeight = S(44); return TRUE;
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)l;
        if (d->itemID == (UINT)-1) return TRUE;
        int i = (int)SendMessageW(g_list, LB_GETITEMDATA, d->itemID, 0); if (i < 0 || i >= g_npl) return TRUE;
        struct pl *p = &g_pl[i]; RECT r = d->rcItem;
        fill(d->hDC, r, C_PANEL, 0);
        if (d->itemState & ODS_SELECTED) { RECT s = {r.left + 2, r.top + 2, r.right - 2, r.bottom - 2}; fill(d->hDC, s, g_t.sel, S(10)); }
        dot(d->hDC, r.left + S(18), (r.top + r.bottom) / 2, S(5), p->banned ? C_BAD : p->online ? C_OK : g_t.dis);
        int tagw = S(130);
        RECT rn = {r.left + S(34), r.top + S(4), r.right - tagw, r.top + S(24)}; txt(d->hDC, m_body, p->banned ? C_BAD : C_TXT, rn, p->name, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        wchar_t sub[120]; swprintf(sub, 120, L"Lv %d  \x00B7  UID %d%ls", p->level, p->label, p->official ? L"  \x00B7  imported" : L"");
        RECT rsub = {r.left + S(34), r.top + S(23), r.right - tagw, r.bottom - 2}; txt(d->hDC, m_small, C_MUTE, rsub, sub, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
        wchar_t tags[60] = L"";
        if (p->banned) wcscat(tags, L"banned  "); if (p->muted) wcscat(tags, L"muted  "); if (!p->pw) wcscat(tags, L"no password");
        RECT rtg = {r.right - tagw, r.top, r.right - S(10), r.bottom}; txt(d->hDC, m_small, p->banned ? C_BAD : C_WARN, rtg, tags, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        return TRUE; }
    case WM_COMMAND:
        if ((HWND)l == g_list && HIWORD(w) == LBN_SELCHANGE) {
            int idx = (int)SendMessageW(g_list, LB_GETCURSEL, 0, 0);
            g_sel = idx >= 0 ? (int)SendMessageW(g_list, LB_GETITEMDATA, idx, 0) : -1; InvalidateRect(h, NULL, FALSE);
            if (g_filter == 6) { g_follow = 1; rebuild_log(); }
        } else if ((HWND)l == g_find && HIWORD(w) == EN_CHANGE) fill_list();
        else if ((HWND)l == g_search && HIWORD(w) == EN_CHANGE) rebuild_log();
        return 0;
    case WM_DATA:
        if (w) fill_list();
        if (g_lines_dirty) rebuild_log();
        InvalidateRect(h, NULL, FALSE); return 0;
    case WM_NCHITTEST: {
        POINT pt = {(short)LOWORD(l), (short)HIWORD(l)}; ScreenToClient(h, &pt);
        if (!IsZoomed(h)) {   /* resize from every edge and corner */
            int e = S(6), L = pt.x < e, Rr = pt.x >= g_cw - e, T = pt.y < e, Bt = pt.y >= g_ch - e;
            if (T && L) return HTTOPLEFT; if (T && Rr) return HTTOPRIGHT; if (Bt && L) return HTBOTTOMLEFT; if (Bt && Rr) return HTBOTTOMRIGHT;
            if (L) return HTLEFT; if (Rr) return HTRIGHT; if (T) return HTTOP; if (Bt) return HTBOTTOM;
        }
        if (pt.y < g_top && hit(pt.x, pt.y) == B_NONE) return HTCAPTION;   /* drag, double-click to maximize, Windows Snap */
        return HTCLIENT; }
    case WM_MOUSEMOVE: {
        int b = hit((short)LOWORD(l), (short)HIWORD(l));
        if (b != g_hover) { g_hover = b; TRACKMOUSEEVENT te = {sizeof te, TME_LEAVE, h, 0}; TrackMouseEvent(&te); InvalidateRect(h, NULL, FALSE); }
        return 0; }
    case WM_MOUSELEAVE: g_hover = 0; InvalidateRect(h, NULL, FALSE); return 0;
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT && g_hover) { SetCursor(LoadCursor(NULL, IDC_HAND)); return TRUE; } break;
    case WM_LBUTTONUP: click(hit((short)LOWORD(l), (short)HIWORD(l))); return 0;
    case WM_CLOSE:
        if (g_proc && g_up) {
            int r = MessageBoxW(h, L"Stop the server too?\n\nYes: stop it.  No: keep it running in the background (open this window again to control it).", APPNAME, MB_YESNOCANCEL | MB_ICONQUESTION);
            if (r == IDCANCEL) return 0;
            if (r == IDYES) stop_server();
        }
        save_ui();
        DestroyWindow(h); return 0;
    case WM_APP + 9: do_wizard(); return 0;
    case WM_TRAY:
        if (l == WM_LBUTTONUP || l == WM_LBUTTONDBLCLK) { ShowWindow(h, SW_SHOW); if (IsIconic(h)) ShowWindow(h, SW_RESTORE); SetForegroundWindow(h); }
        return 0;
    case WM_DESTROY: Shell_NotifyIconW(NIM_DELETE, &g_tray); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

/* The Rozefield copy keeps its Unity window settings under its own name (app.info = Rozefield), so it started with
 * defaults: wrong monitor / fullscreen mode / refresh, which flickers on a second screen. Copy the window and quality
 * settings from the official copy (HKCU\\Software\\Inutan\\OverField) every start, so both behave the same. */
static int sync_screen_prefs(void) {
    HKEY src, dst; int n = 0;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Inutan\\OverField", 0, KEY_READ, &src) != ERROR_SUCCESS) return 0;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Rozefield\\Rozefield", 0, NULL, 0, KEY_WRITE, NULL, &dst, NULL) != ERROR_SUCCESS) { RegCloseKey(src); return 0; }
    for (DWORD i = 0;; i++) {
        wchar_t name[512]; DWORD nl = 512, type, dl = 0;
        if (RegEnumValueW(src, i, name, &nl, NULL, &type, NULL, &dl) != ERROR_SUCCESS) break;
        if (wcsncmp(name, L"Screenmanager", 13) && wcsncmp(name, L"UnitySelectMonitor", 18) && wcsncmp(name, L"UnityGraphicsQuality", 20)) continue;
        BYTE *data = (BYTE *)malloc(dl + 2); DWORD dl2 = dl; nl = 512;
        if (RegEnumValueW(src, i, name, &nl, NULL, &type, data, &dl2) == ERROR_SUCCESS && RegSetValueExW(dst, name, 0, type, data, dl2) == ERROR_SUCCESS) n++;
        free(data);
    }
    RegCloseKey(src); RegCloseKey(dst);
    return n;
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE hp, LPSTR cmd, int show) {
    /* one panel only: a second start brings the open one to the front (also when it is in the tray) */
    HANDLE mx = CreateMutexW(NULL, TRUE, L"Local\\RozefieldServerPanel");
    HANDLE pidmap = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(DWORD), L"Local\\RozefieldServerPanelPid");
    DWORD *pidp = pidmap ? (DWORD *)MapViewOfFile(pidmap, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(DWORD)) : NULL;
    if (GetLastError() == ERROR_ALREADY_EXISTS || (mx && WaitForSingleObject(mx, 0) == WAIT_TIMEOUT)) {
        HWND w = FindWindowW(L"RozefieldServerPanel", NULL);
        if (w) { ShowWindow(w, SW_SHOW); ShowWindow(w, SW_RESTORE); SetForegroundWindow(w); return 0; }
        /* the other panel has no window (stuck while closing): end it and carry on */
        if (pidp && *pidp && *pidp != GetCurrentProcessId()) {
            HANDLE old = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, *pidp);
            if (old) { TerminateProcess(old, 0); WaitForSingleObject(old, 5000); CloseHandle(old); }
        }
        if (mx) WaitForSingleObject(mx, 5000);   /* now ours (abandoned by the ended panel) */
    }
    if (pidp) *pidp = GetCurrentProcessId();
    GetModuleFileNameA(NULL, g_dir, MAX_PATH); char *sl = strrchr(g_dir, '\\'); if (sl) sl[1] = 0;
    InitializeCriticalSection(&g_cs);
    WSADATA wd; WSAStartup(MAKEWORD(2, 2), &wd);
    f_title = CreateFontW(-36, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Bahnschrift SemiBold");
    f_h = CreateFontW(-18, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Bahnschrift SemiBold");
    f_body = CreateFontW(-15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    f_small = CreateFontW(-13, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    f_btn = CreateFontW(-18, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Bahnschrift SemiBold");
    f_mono = CreateFontW(-13, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, L"Cascadia Mono");
    { HDC sdc = GetDC(NULL); g_dpi = GetDeviceCaps(sdc, LOGPIXELSX); ReleaseDC(NULL, sdc); if (g_dpi < 96) g_dpi = 96; }
    m_title = CreateFontW(-S(18), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Bahnschrift SemiBold");
    m_h = CreateFontW(-S(17), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Bahnschrift SemiBold");
    m_body = CreateFontW(-S(14), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    m_small = CreateFontW(-S(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    m_icon = CreateFontW(-S(15), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe MDL2 Assets");
    m_cap = CreateFontW(-S(10), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe MDL2 Assets");
    m_mono = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, L"Cascadia Mono");
    {   /* theme: saved choice (Auto follows Windows); dark title bars and controls where Windows offers them */
        char ip[MAX_PATH]; conn_ini(ip); g_theme_mode = GetPrivateProfileIntA("ui", "theme", 0, ip); if (g_theme_mode < 0 || g_theme_mode > 2) g_theme_mode = 0;
        HMODULE dw = LoadLibraryW(L"dwmapi.dll"), ux = LoadLibraryW(L"uxtheme.dll");
        if (dw) p_dwm_set = (dwm_set_t)(void *)GetProcAddress(dw, "DwmSetWindowAttribute");
        if (ux) { p_set_theme = (set_theme_t)(void *)GetProcAddress(ux, "SetWindowTheme");
                  typedef int (WINAPI *pam_t)(int); pam_t pam = (pam_t)(void *)GetProcAddress(ux, MAKEINTRESOURCEA(135)); if (pam) pam(1); }
        apply_theme();
        g_cbt = SetWindowsHookExW(WH_CBT, cbt_hook, NULL, GetCurrentThreadId());
    }
    f_icon = CreateFontW(-16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe MDL2 Assets");
    LoadLibraryW(L"Msftedit.dll");

    WNDCLASSW wc = {0}; wc.lpfnWndProc = WndProc; wc.hInstance = hi; wc.lpszClassName = L"RozefieldServerPanel";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.hIcon = LoadIcon(NULL, IDI_APPLICATION); RegisterClassW(&wc);
    WNDCLASSW dc = {0}; dc.lpfnWndProc = DlgProc; dc.hInstance = hi; dc.lpszClassName = L"RzDlg"; dc.hCursor = LoadCursor(NULL, IDC_ARROW); RegisterClassW(&dc);
    /* resizable window without the system frame: last size and place come back (if still on a screen) */
    char ip[MAX_PATH]; conn_ini(ip);
    int ww = GetPrivateProfileIntA("ui", "w", S(1240), ip), wh = GetPrivateProfileIntA("ui", "h", S(800), ip), wmax = GetPrivateProfileIntA("ui", "max", 0, ip);
    if (ww < S(960)) ww = S(960); if (wh < S(640)) wh = S(640);
    int wx = GetPrivateProfileIntA("ui", "x", -32000, ip), wy = GetPrivateProfileIntA("ui", "y", -32000, ip);
    { RECT t = {wx, wy, wx + ww, wy + wh}; RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
      if (wx == -32000 || !MonitorFromRect(&t, MONITOR_DEFAULTTONULL)) {
          if (ww > wa.right - wa.left) ww = wa.right - wa.left; if (wh > wa.bottom - wa.top) wh = wa.bottom - wa.top;
          wx = wa.left + (wa.right - wa.left - ww) / 2; wy = wa.top + (wa.bottom - wa.top - wh) / 2; } }
    g_win = CreateWindowExW(WS_EX_APPWINDOW, L"RozefieldServerPanel", APPNAME, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                            wx, wy, ww, wh, NULL, NULL, hi, NULL);
    if (p_dwm_set) { int corner = 2; p_dwm_set(g_win, 33, &corner, sizeof corner); }   /* Windows 11 rounded corners */
    dark_frame(g_win);
    g_find = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10, g_win, NULL, hi, NULL);
    SendMessageW(g_find, EM_SETCUEBANNER, TRUE, (LPARAM)L"Find name or UID");
    g_list = CreateWindowExW(0, L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                             0, 0, 10, 10, g_win, NULL, hi, NULL);
    g_search = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10, g_win, NULL, hi, NULL);
    SendMessageW(g_search, EM_SETCUEBANNER, TRUE, (LPARAM)L"Search the log");
    g_logv = CreateWindowExW(0, MSFTEDIT_CLASS, L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
                             0, 0, 10, 10, g_win, NULL, hi, NULL);
    SendMessageW(g_logv, EM_EXLIMITTEXT, 0, 0x7FFFFFFF); SendMessageW(g_logv, EM_SETBKGNDCOLOR, 0, C_PANEL);
    SendMessageW(g_find, WM_SETFONT, (WPARAM)m_body, TRUE); SendMessageW(g_search, WM_SETFONT, (WPARAM)m_body, TRUE);
    SendMessageW(g_logv, WM_SETFONT, (WPARAM)m_mono, TRUE); SendMessageW(g_list, WM_SETFONT, (WPARAM)m_body, TRUE);
    SendMessageW(g_list, LB_SETITEMHEIGHT, 0, S(44));
    SendMessageW(g_find, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELONG(S(8), S(8))); SendMessageW(g_search, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELONG(S(8), S(8)));
    SetWindowPos(g_win, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);   /* drop the system frame */
    apply_theme(); layout();
    g_bg = strstr(cmd, "--background") != NULL;
    g_tray.cbSize = sizeof g_tray; g_tray.hWnd = g_win; g_tray.uID = 1; g_tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_tray.uCallbackMessage = WM_TRAY; g_tray.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)); if (!g_tray.hIcon) g_tray.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wcscpy(g_tray.szTip, APPNAME L" - click to open"); Shell_NotifyIconW(NIM_ADD, &g_tray);
    if (!g_bg) { ShowWindow(g_win, wmax ? SW_SHOWMAXIMIZED : show); UpdateWindow(g_win); }
    load_conn();
    { HKEY k; wchar_t v[MAX_PATH * 2]; DWORD sz = sizeof v;   /* start-with-Windows entry from before the rename -> this exe */
      if (RegGetValueW(HKEY_CURRENT_USER, RUNKEY, L"Rozefield Server", RRF_RT_REG_SZ, NULL, v, &sz) == ERROR_SUCCESS) autostart_set(1); (void)k; }
    note(APPNAME L" opened.");
    { int n = sync_screen_prefs(); wchar_t m[160];
      swprintf(m, 160, n ? L"Window settings copied from your official game (%d) - same screen, mode and refresh." : L"No official window settings found to copy.", n); note(m); }
    if (!g_remote) read_token(); else note(L"Connected to %hs (Connect to change).", g_host);
    CloseHandle(CreateThread(NULL, 0, poller, NULL, 0, NULL));
    Sleep(900);
    if (!g_up && !strstr(cmd, "--no-start")) start_server();   /* opening the panel starts the server */
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    /* settings are saved in WM_CLOSE; end now without waiting on the network threads, so nothing stays behind */
    Shell_NotifyIconW(NIM_DELETE, &g_tray);
    TerminateProcess(GetCurrentProcess(), 0);
    return 0;
}
