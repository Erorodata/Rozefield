/* Overfield Capture — Privacy-First Community Capture Tool for Rozefield.
 *
 * Passively captures OverField official game server traffic (TCP port 11001) using
 * embedded WinDivert (read-only sniff — zero game file changes, zero injection, zero Wireshark).
 *
 * PRIVACY BY DESIGN (redacted BEFORE writing to disk):
 *   - Strips bodies of all login/auth/token/device/log/chat messages:
 *       1001-1004 (VerifyLoginToken, PlayerLogin), 2201-2204 (ClientLog),
 *       1933-1938 (Chat), 2012-2014 (PrivateChat), 1513-1514 (ChangeSign).
 *   - Never records IP addresses, login tokens, SDK UIDs, device IDs, or chat text.
 *
 * Output format: standard RZSAVE2 (.rzcap) — inspectable with `py devtools/inspect_rzcap.py`.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <conio.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "windivert.h"
#include "windivert_embed.h"

#define GATE_PORT 11001

typedef HANDLE (*tWDOpen)(const char *, WINDIVERT_LAYER, INT16, UINT64);
typedef BOOL   (*tWDRecv)(HANDLE, VOID *, UINT, UINT *, WINDIVERT_ADDRESS *);
typedef BOOL   (*tWDClose)(HANDLE);

static tWDOpen  pWDOpen  = NULL;
static tWDRecv  pWDRecv  = NULL;
static tWDClose pWDClose = NULL;

static volatile LONG g_running   = 1;
static volatile LONG g_pk_game   = 0;
static volatile LONG g_msg_saved = 0;
static volatile LONG g_msg_redac = 0;
static uint8_t       g_seen_id[65536];
static volatile LONG g_unique_id = 0;

static FILE *g_out = NULL;
static CRITICAL_SECTION g_out_cs;
static char g_exedir[MAX_PATH];
static char g_outpath[MAX_PATH];

/* ---- Protobuf head parser ---- */
static uint64_t rd_varint(const unsigned char **p, const unsigned char *e) {
    uint64_t v = 0; int sh = 0;
    while (*p < e && sh < 64) {
        unsigned char b = *(*p)++;
        v |= (uint64_t)(b & 0x7F) << sh;
        if (!(b & 0x80)) break;
        sh += 7;
    }
    return v;
}

struct head { uint64_t packet_id, msg_id, flag, body_len, seq; };
static void parse_head(const unsigned char *p, const unsigned char *e, struct head *h) {
    memset(h, 0, sizeof *h);
    while (p < e) {
        uint64_t k = rd_varint(&p, e);
        int f = (int)(k >> 3), wt = (int)(k & 7);
        if (wt == 0) {
            uint64_t v = rd_varint(&p, e);
            if (f == 1) h->packet_id = v;
            else if (f == 2) h->msg_id = v;
            else if (f == 3) h->flag = v;
            else if (f == 4) h->body_len = v;
            else if (f == 6) h->seq = v;
        } else if (wt == 2) {
            uint64_t l = rd_varint(&p, e);
            p += l;
        } else if (wt == 1) p += 8;
        else if (wt == 5) p += 4;
        else break;
    }
}

/* Strip body of ALL auth, token, device, client-log, signature, and chat messages */
static int is_private_msg(uint64_t id) {
    switch (id) {
        case 1001: case 1002: case 1003: case 1004: /* VerifyLoginToken, PlayerLogin */
        case 2201: case 2202: case 2203: case 2204: /* ClientLogAuth, ClientLogMessage */
        case 1933: case 1934: case 1936: case 1938: /* SendChatMsg, ChatMsgNotice, ChatRecord */
        case 2012: case 2013: case 2014:            /* PrivateChat* */
        case 1513: case 1514:                       /* ChangeSign */
            return 1;
        default:
            return 0;
    }
}

static double now_sec(void) {
    FILETIME ft; GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER u; u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
    return (double)(u.QuadPart - 116444736000000000ULL) / 10000000.0;
}

static void write_frame(int dir, uint16_t conn, const unsigned char *raw, uint32_t len) {
    if (!g_out || len < 2) return;
    uint32_t hl = ((uint32_t)raw[0] << 8) | raw[1];
    uint32_t keep = len;
    uint64_t mid = 0;
    if (2 + hl <= len) {
        struct head h;
        parse_head(raw + 2, raw + 2 + hl, &h);
        mid = h.msg_id;
        if (is_private_msg(mid)) {
            keep = 2 + hl; /* keep header only, drop private body completely */
            InterlockedIncrement(&g_msg_redac);
        }
    }
    if (mid > 0 && mid < 65536 && !g_seen_id[mid]) {
        g_seen_id[mid] = 1;
        InterlockedIncrement(&g_unique_id);
    }

    unsigned char hdr[15];
    double ts = now_sec();
    hdr[0] = (unsigned char)dir;
    memcpy(hdr + 1, &conn, 2);
    memcpy(hdr + 3, &ts, 8);
    memcpy(hdr + 11, &keep, 4);

    EnterCriticalSection(&g_out_cs);
    if (g_out) {
        fwrite(hdr, 1, 15, g_out);
        fwrite(raw, 1, keep, g_out);
    }
    LeaveCriticalSection(&g_out_cs);
    InterlockedIncrement(&g_msg_saved);
}

/* ---- Lightweight TCP stream reassembly & OverField frame splitter ---- */
struct half_stream {
    int inited;
    uint32_t next_seq;
    unsigned char *buf;
    size_t len, cap;
};

struct tcpflow {
    uint16_t lport;
    struct half_stream s[2]; /* 0 = C2S, 1 = S2C */
};
static struct tcpflow g_flows[16];

static void stream_append(struct half_stream *hs, const unsigned char *data, int n) {
    if (n <= 0) return;
    if (hs->len + (size_t)n > hs->cap) {
        size_t nc = hs->cap ? hs->cap * 2 : 65536;
        while (nc < hs->len + (size_t)n) nc *= 2;
        if (nc > (32u << 20)) { hs->len = 0; return; }
        unsigned char *nb = (unsigned char *)realloc(hs->buf, nc);
        if (!nb) return;
        hs->buf = nb; hs->cap = nc;
    }
    memcpy(hs->buf + hs->len, data, (size_t)n);
    hs->len += (size_t)n;
}

static void stream_drain_frames(struct half_stream *hs, int dir, uint16_t conn) {
    size_t off = 0;
    while (hs->len - off >= 4) {
        uint32_t flen = ((uint32_t)hs->buf[off] << 24) | ((uint32_t)hs->buf[off + 1] << 16) |
                        ((uint32_t)hs->buf[off + 2] << 8) | (uint32_t)hs->buf[off + 3];
        if (flen < 2 || flen > (16u << 20)) {
            /* Resync if stream started mid-connection */
            off = hs->len;
            break;
        }
        if (hs->len - off < 4 + (size_t)flen) break;
        write_frame(dir, conn, hs->buf + off + 4, flen);
        off += 4 + (size_t)flen;
    }
    if (off > 0) {
        if (off < hs->len) memmove(hs->buf, hs->buf + off, hs->len - off);
        hs->len -= off;
    }
}

static void handle_tcp_segment(struct tcpflow *fl, int dir, uint32_t seq, int syn, const unsigned char *data, int n) {
    struct half_stream *hs = &fl->s[dir];
    if (syn) {
        hs->inited = 1;
        hs->next_seq = seq + 1;
        hs->len = 0;
        return;
    }
    if (n <= 0) return;
    if (!hs->inited) {
        hs->inited = 1;
        hs->next_seq = seq;
    }
    int32_t diff = (int32_t)(seq - hs->next_seq);
    if (diff < 0) {
        /* Overlap / retransmit */
        int skip = -diff;
        if (skip >= n) return;
        data += skip; n -= skip;
        seq += (uint32_t)skip;
    } else if (diff > 0 && diff < (4 << 20)) {
        /* Packet gap: reset framing buffer to avoid misaligned parse */
        hs->len = 0;
        hs->next_seq = seq;
    }
    stream_append(hs, data, n);
    hs->next_seq = seq + (uint32_t)n;
    stream_drain_frames(hs, dir, fl->lport);
}

static void watch_packet(const unsigned char *pkt, int n) {
    if (n < 40 || (pkt[0] >> 4) != 4 || pkt[9] != 6) return;
    int ihl = (pkt[0] & 15) * 4;
    int tl  = (pkt[2] << 8) | pkt[3];
    if (tl > n || tl < ihl + 20) tl = n;
    const unsigned char *tcp = pkt + ihl;
    if (ihl + 20 > tl) return;
    uint16_t sp = (tcp[0] << 8) | tcp[1];
    uint16_t dp = (tcp[2] << 8) | tcp[3];
    uint32_t seq = ((uint32_t)tcp[4] << 24) | ((uint32_t)tcp[5] << 16) |
                   ((uint32_t)tcp[6] << 8)  | (uint32_t)tcp[7];
    int thl = (tcp[12] >> 4) * 4;
    int syn = tcp[13] & 2;
    if (ihl + thl > tl) return;

    int dir;
    if (dp == GATE_PORT) dir = 0;
    else if (sp == GATE_PORT) dir = 1;
    else return;

    InterlockedIncrement(&g_pk_game);
    uint16_t lport = (dir == 0) ? sp : dp;
    struct tcpflow *fl = NULL;
    for (int i = 0; i < 16; i++) if (g_flows[i].lport == lport) { fl = &g_flows[i]; break; }
    if (!fl) for (int i = 0; i < 16; i++) if (!g_flows[i].lport) { fl = &g_flows[i]; fl->lport = lport; break; }
    if (!fl) return;

    handle_tcp_segment(fl, dir, seq, syn, tcp + thl, tl - ihl - thl);
}

/* ---- Embedded WinDivert loader ---- */
static int write_if_changed(const char *path, const unsigned char *d, DWORD n) {
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) { DWORD sz = GetFileSize(f, NULL); CloseHandle(f); if (sz == n) return 1; }
    f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    DWORD w = 0; WriteFile(f, d, n, &w, NULL); CloseHandle(f);
    return w == n;
}

static int wd_load(void) {
    char dir[MAX_PATH], dllp[MAX_PATH], sysp[MAX_PATH];
    if (!GetEnvironmentVariableA("LOCALAPPDATA", dir, MAX_PATH)) snprintf(dir, sizeof dir, "%s", g_exedir);
    strncat(dir, "\\RozefieldCapture", sizeof dir - strlen(dir) - 1);
    CreateDirectoryA(dir, NULL);
    snprintf(dllp, sizeof dllp, "%s\\WinDivert.dll", dir);
    snprintf(sysp, sizeof sysp, "%s\\WinDivert64.sys", dir);
    if (!write_if_changed(dllp, WD_DLL, sizeof WD_DLL) || !write_if_changed(sysp, WD_SYS, sizeof WD_SYS)) return 0;
    HMODULE m = LoadLibraryA(dllp);
    if (!m) return 0;
    pWDOpen  = (tWDOpen)GetProcAddress(m, "WinDivertOpen");
    pWDRecv  = (tWDRecv)GetProcAddress(m, "WinDivertRecv");
    pWDClose = (tWDClose)GetProcAddress(m, "WinDivertClose");
    return pWDOpen && pWDRecv && pWDClose;
}

static int is_admin(void) {
    BOOL r = FALSE; HANDLE tok = NULL;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok)) {
        TOKEN_ELEVATION e; DWORD sz = 0;
        if (GetTokenInformation(tok, TokenElevation, &e, sizeof e, &sz)) r = e.TokenIsElevated;
        CloseHandle(tok);
    }
    return r;
}

static HANDLE g_wd = INVALID_HANDLE_VALUE;

static DWORD WINAPI sniff_thread(LPVOID unused) {
    (void)unused;
    static unsigned char pkt[65536 + 64];
    UINT n = 0; WINDIVERT_ADDRESS addr;
    while (g_running && pWDRecv(g_wd, pkt, sizeof pkt, &n, &addr)) {
        watch_packet(pkt, (int)n);
    }
    return 0;
}

static BOOL WINAPI ctrl_handler(DWORD type) {
    (void)type;
    InterlockedExchange(&g_running, 0);
    if (g_wd != INVALID_HANDLE_VALUE) { pWDClose(g_wd); g_wd = INVALID_HANDLE_VALUE; }
    return TRUE;
}

int main(void) {
    GetModuleFileNameA(NULL, g_exedir, MAX_PATH);
    char *sl = strrchr(g_exedir, '\\'); if (sl) *sl = 0;

    if (!is_admin()) {
        wchar_t me[MAX_PATH]; GetModuleFileNameW(NULL, me, MAX_PATH);
        SHELLEXECUTEINFOW ei = { sizeof ei };
        ei.lpVerb = L"runas"; ei.lpFile = me; ei.nShow = SW_SHOWNORMAL;
        if (ShellExecuteExW(&ei)) return 0;
        printf("ERROR: Administrator rights are required to capture network traffic.\nPress any key to exit...");
        _getch();
        return 1;
    }

    SetConsoleTitleA("Overfield Capture — Rozefield Community Capture Tool");
    SetConsoleCtrlHandler(ctrl_handler, TRUE);
    InitializeCriticalSection(&g_out_cs);

    printf("==================================================================\n");
    printf("  Overfield Capture  |  Rozefield Community Preservation Tool\n");
    printf("==================================================================\n");
    printf("  - Read-only passive sniff on TCP port 11001 (zero game edits).\n");
    printf("  - Privacy-first: login tokens, UIDs, device IDs, logs, and ALL\n");
    printf("    chat messages are stripped BEFORE anything touches disk.\n");
    printf("  - Works even if Official OverField is already open!\n");
    printf("------------------------------------------------------------------\n");

    if (!wd_load()) {
        printf("ERROR: Could not unpack WinDivert driver.\nPress any key to exit...");
        _getch();
        return 1;
    }

    char capdir[MAX_PATH];
    snprintf(capdir, sizeof capdir, "%s\\captures", g_exedir);
    CreateDirectoryA(capdir, NULL);

    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    snprintf(g_outpath, sizeof g_outpath, "%s\\capture_%04d%02d%02d_%02d%02d%02d.rzcap",
             capdir, lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday, lt->tm_hour, lt->tm_min, lt->tm_sec);

    g_out = fopen(g_outpath, "wb");
    if (!g_out) {
        printf("ERROR: Cannot create %s\nPress any key to exit...", g_outpath);
        _getch();
        return 1;
    }
    fprintf(g_out, "RZSAVE2\n{\"format\":\"rzcap/1\",\"redacted\":true,\"tool\":\"Overfield Capture\",\"created\":%lld}\n", (long long)now);
    fflush(g_out);

    g_wd = pWDOpen("tcp and (tcp.SrcPort == 11001 or tcp.DstPort == 11001)", WINDIVERT_LAYER_NETWORK, 0,
                   WINDIVERT_FLAG_SNIFF | WINDIVERT_FLAG_RECV_ONLY);
    if (g_wd == INVALID_HANDLE_VALUE) {
        printf("ERROR: WinDivertOpen failed (code %lu).\nPress any key to exit...", GetLastError());
        fclose(g_out); _getch();
        return 1;
    }

    HANDLE th = CreateThread(NULL, 0, sniff_thread, NULL, 0, NULL);
    printf("Recording to: %s\n", g_outpath);
    printf("Play Official OverField now! Press [S] or [Q] when finished.\n\n");

    LONG last_m = -1;
    while (g_running) {
        if (_kbhit()) {
            int ch = _getch();
            if (ch == 's' || ch == 'S' || ch == 'q' || ch == 'Q' || ch == 3) {
                InterlockedExchange(&g_running, 0);
                break;
            }
        }
        LONG m = g_msg_saved;
        if (m != last_m) {
            last_m = m;
            printf("\r  TCP pkts: %-7ld | Gameplay msgs saved: %-7ld | Unique types: %-4ld | Private redacted: %-4ld   ",
                   g_pk_game, g_msg_saved, g_unique_id, g_msg_redac);
            fflush(stdout);
        }
        Sleep(250);
    }

    if (g_wd != INVALID_HANDLE_VALUE) { pWDClose(g_wd); g_wd = INVALID_HANDLE_VALUE; }
    if (th) { WaitForSingleObject(th, 1500); CloseHandle(th); }

    EnterCriticalSection(&g_out_cs);
    if (g_out) { fflush(g_out); fclose(g_out); g_out = NULL; }
    LeaveCriticalSection(&g_out_cs);

    printf("\n\n------------------------------------------------------------------\n");
    printf("  Capture saved cleanly!\n");
    printf("  File     : %s\n", g_outpath);
    printf("  Messages : %ld saved (%ld unique types, %ld private redacted)\n", g_msg_saved, g_unique_id, g_msg_redac);
    printf("  Next step: Upload this .rzcap file to GitHub Issues/Discussions\n");
    printf("             at https://github.com/Erorodata/Rozefield\n");
    printf("------------------------------------------------------------------\n");
    printf("Press any key to close...");
    _getch();
    return 0;
}
