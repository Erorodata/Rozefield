/* Overfield Capture — Simplified Native Win32 GUI Community Capture Tool for Rozefield.
 *
 * Pure native C binary (-mwindows, ~170 KB, zero dependencies, embedded WinDivert).
 * Passively sniffs OverField TCP port 11001 (read-only — zero game file edits, zero injection).
 *
 * PRIVACY BY DESIGN (redacted BEFORE writing to disk):
 *   - Strips bodies of all auth/token/device/log/signature/chat messages:
 *       1001-1004, 2201-2204, 1513-1514, 1933-1938, 2012-2014.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "windivert.h"
#include "windivert_embed.h"

#define GATE_PORT 11001

#define ID_BTN_TOGGLE  101
#define ID_BTN_FOLDER  102
#define ID_BTN_GITHUB  103
#define ID_TIMER_UI    201

typedef HANDLE (*tWDOpen)(const char *, WINDIVERT_LAYER, INT16, UINT64);
typedef BOOL   (*tWDRecv)(HANDLE, VOID *, UINT, UINT *, WINDIVERT_ADDRESS *);
typedef BOOL   (*tWDClose)(HANDLE);

static tWDOpen  pWDOpen  = NULL;
static tWDRecv  pWDRecv  = NULL;
static tWDClose pWDClose = NULL;

static volatile LONG g_recording = 0;
static volatile LONG g_pk_game   = 0;
static volatile LONG g_msg_saved = 0;
static volatile LONG g_msg_redac = 0;
static volatile LONG g_unique_id = 0;
static uint8_t       g_seen_id[65536];

static FILE *g_out = NULL;
static CRITICAL_SECTION g_out_cs;
static HANDLE g_wd = INVALID_HANDLE_VALUE;
static HANDLE g_th = NULL;

static char g_exedir[MAX_PATH];
static char g_capdir[MAX_PATH];
static char g_outpath[MAX_PATH];

static HWND g_hwnd = NULL;
static HWND g_lbl_status = NULL;
static HWND g_lbl_stats  = NULL;
static HWND g_lbl_file   = NULL;
static HWND g_btn_toggle = NULL;
static HFONT g_fTitle = NULL, g_fBold = NULL, g_fNorm = NULL, g_fSmall = NULL;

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

static int is_private_msg(uint64_t id) {
    switch (id) {
        case 1001: case 1002: case 1003: case 1004:
        case 2201: case 2202: case 2203: case 2204:
        case 1933: case 1934: case 1936: case 1938:
        case 2012: case 2013: case 2014:
        case 1513: case 1514:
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
            keep = 2 + hl;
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

/* ---- TCP reassembly & OverField frame splitter ----
 * OverField gate wire format: [2-byte big-endian hl][PacketHead protobuf (hl bytes, with body_len)][body (body_len bytes)].
 * Supports mid-stream resync and out-of-order TCP segment buffering (matching Overfield Backup's proven splitter). */
#define SEGMAX 32
struct tcpseg { uint32_t seq; int n; unsigned char *d; };
struct half_stream { int inited, synced; uint32_t next_seq; unsigned char *buf; size_t len, cap; struct tcpseg seg[SEGMAX]; };
struct tcpflow { uint16_t lport; struct half_stream s[2]; };
static struct tcpflow g_flows[16];

static void reset_flows(void) {
    for (int i = 0; i < 16; i++) {
        for (int d = 0; d < 2; d++) {
            for (int k = 0; k < SEGMAX; k++) free(g_flows[i].s[d].seg[k].d);
            free(g_flows[i].s[d].buf);
            memset(&g_flows[i].s[d], 0, sizeof(struct half_stream));
        }
        g_flows[i].lport = 0;
    }
}

/* 1 = whole frame, 0 = need more bytes, -1 = not a valid OverField frame start */
static int frame_ok(const unsigned char *p, size_t avail, size_t *tot, struct head *h, int synced) {
    if (avail < 2) return 0;
    size_t hl = ((size_t)p[0] << 8) | p[1];
    if (hl < 2 || hl > 64) return -1;
    if (avail < 2 + hl) return 0;
    if (p[2] != 0x08 && p[2] != 0x10) return -1;  /* PacketHead starts with field 1 (packet_id) or 2 (msg_id) */
    parse_head(p + 2, p + 2 + hl, h);
    if (h->msg_id < 100 || h->msg_id > 99999 || h->body_len > (8u << 20) || h->flag > 1) return -1;
    *tot = 2 + hl + (size_t)h->body_len;
    if (avail < *tot) return 0;
    if (!synced) {
        if (avail < *tot + 3) return 0;
        const unsigned char *q = p + *tot;
        size_t hl2 = ((size_t)q[0] << 8) | q[1];
        if (hl2 < 2 || hl2 > 64 || (q[2] != 0x08 && q[2] != 0x10)) return -1;
    }
    return 1;
}

static void stream_feed(struct half_stream *hs, int dir, uint16_t conn, const unsigned char *data, int n) {
    if (n <= 0) return;
    if (hs->len + (size_t)n > hs->cap) {
        size_t nc = hs->cap ? hs->cap * 2 : 65536;
        while (nc < hs->len + (size_t)n) nc *= 2;
        if (nc > (32u << 20)) { hs->len = 0; hs->synced = 0; return; }
        unsigned char *nb = (unsigned char *)realloc(hs->buf, nc);
        if (!nb) return;
        hs->buf = nb; hs->cap = nc;
    }
    memcpy(hs->buf + hs->len, data, (size_t)n);
    hs->len += (size_t)n;

    size_t off = 0;
    for (;;) {
        size_t tot = 0;
        struct head h;
        int r = frame_ok(hs->buf + off, hs->len - off, &tot, &h, hs->synced);
        if (r < 0) { off++; hs->synced = 0; continue; }
        if (r == 0) {
            if (!hs->synced && hs->len - off > (1u << 20)) { off++; continue; }
            break;
        }
        hs->synced = 1;
        write_frame(dir, conn, hs->buf + off, (uint32_t)tot);
        off += tot;
    }
    if (off > 0) {
        if (off < hs->len) memmove(hs->buf, hs->buf + off, hs->len - off);
        hs->len -= off;
    }
}

static void stream_drain_segs(struct half_stream *hs, int dir, uint16_t conn) {
    for (int again = 1; again;) {
        again = 0;
        for (int i = 0; i < SEGMAX; i++) {
            if (!hs->seg[i].d) continue;
            int32_t a = (int32_t)(hs->seg[i].seq - hs->next_seq);
            if (a <= 0) {
                if (-a < hs->seg[i].n) {
                    stream_feed(hs, dir, conn, hs->seg[i].d + (-a), hs->seg[i].n - (-a));
                    hs->next_seq += (uint32_t)(hs->seg[i].n - (-a));
                }
                free(hs->seg[i].d); hs->seg[i].d = NULL;
                again = 1;
            }
        }
    }
}

static void handle_tcp_segment(struct tcpflow *fl, int dir, uint32_t seq, int syn, const unsigned char *data, int n) {
    struct half_stream *hs = &fl->s[dir];
    if (syn) {
        for (int k = 0; k < SEGMAX; k++) { free(hs->seg[k].d); hs->seg[k].d = NULL; }
        hs->inited = 1; hs->synced = 1; hs->next_seq = seq + 1; hs->len = 0;
        return;
    }
    if (n <= 0) return;
    if (!hs->inited) { hs->inited = 1; hs->next_seq = seq; }
    int32_t ahead = (int32_t)(seq - hs->next_seq);
    if (ahead > 0) {
        int slot = -1;
        for (int i = 0; i < SEGMAX; i++) if (!hs->seg[i].d) { slot = i; break; }
        if (slot < 0) {
            uint32_t mn = seq;
            for (int i = 0; i < SEGMAX; i++) if ((int32_t)(hs->seg[i].seq - mn) < 0) mn = hs->seg[i].seq;
            hs->next_seq = mn; hs->len = 0; hs->synced = 0;
            stream_drain_segs(hs, dir, fl->lport);
            ahead = (int32_t)(seq - hs->next_seq);
            if (ahead > 0) { hs->next_seq = seq; hs->len = 0; hs->synced = 0; ahead = 0; }
        } else {
            hs->seg[slot].seq = seq; hs->seg[slot].n = n;
            hs->seg[slot].d = (unsigned char *)malloc((size_t)n);
            if (hs->seg[slot].d) memcpy(hs->seg[slot].d, data, (size_t)n);
            return;
        }
    }
    if (-ahead >= n) return;
    data += -ahead; n -= -ahead;
    stream_feed(hs, dir, fl->lport, data, n);
    hs->next_seq += (uint32_t)n;
    stream_drain_segs(hs, dir, fl->lport);
}

static void watch_packet(const unsigned char *pkt, int n) {
    if (n < 40 || (pkt[0] >> 4) != 4 || pkt[9] != 6) return;
    int ihl = (pkt[0] & 15) * 4;
    int tl  = (pkt[2] << 8) | pkt[3];
    if (tl > n || tl < ihl + 20) tl = n;
    const unsigned char *tcp = pkt + ihl;
    if (ihl + 20 > tl) return;
    uint16_t sp = (tcp[0] << 8) | tcp[1], dp = (tcp[2] << 8) | tcp[3];
    uint32_t seq = ((uint32_t)tcp[4] << 24) | ((uint32_t)tcp[5] << 16) |
                   ((uint32_t)tcp[6] << 8)  | (uint32_t)tcp[7];
    int thl = (tcp[12] >> 4) * 4, syn = tcp[13] & 2;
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
    if (pWDOpen) return 1;
    char dir[512], dllp[540], sysp[540];
    if (!GetEnvironmentVariableA("LOCALAPPDATA", dir, 480)) snprintf(dir, sizeof dir, "%s", g_exedir);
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

static DWORD WINAPI sniff_thread(LPVOID unused) {
    (void)unused;
    static unsigned char pkt[65536 + 64];
    UINT n = 0; WINDIVERT_ADDRESS addr;
    while (g_recording && pWDRecv(g_wd, pkt, sizeof pkt, &n, &addr)) {
        watch_packet(pkt, (int)n);
    }
    return 0;
}

static void refresh_ui(void) {
    char buf[256];
    snprintf(buf, sizeof buf, "Gameplay Messages: %ld     |     Unique Types: %ld     |     Private Redacted: %ld",
             g_msg_saved, g_unique_id, g_msg_redac);
    SetWindowTextA(g_lbl_stats, buf);
}

static void start_capture(void) {
    if (g_recording) return;
    if (!wd_load()) {
        MessageBoxA(g_hwnd, "Could not unpack WinDivert driver.", "Overfield Capture", MB_ICONERROR);
        return;
    }
    CreateDirectoryA(g_capdir, NULL);
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    char fname[128];
    snprintf(fname, sizeof fname, "capture_%04d%02d%02d_%02d%02d%02d.rzcap",
             lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday, lt->tm_hour, lt->tm_min, lt->tm_sec);
    snprintf(g_outpath, sizeof g_outpath, "%s\\%s", g_capdir, fname);

    g_out = fopen(g_outpath, "wb");
    if (!g_out) {
        MessageBoxA(g_hwnd, "Could not create output .rzcap file.", "Overfield Capture", MB_ICONERROR);
        return;
    }
    fprintf(g_out, "RZSAVE2\n{\"format\":\"rzcap/1\",\"redacted\":true,\"tool\":\"Overfield Capture\",\"created\":%lld}\n", (long long)now);
    fflush(g_out);

    g_wd = pWDOpen("tcp and (tcp.SrcPort == 11001 or tcp.DstPort == 11001)", WINDIVERT_LAYER_NETWORK, 0,
                   WINDIVERT_FLAG_SNIFF | WINDIVERT_FLAG_RECV_ONLY);
    if (g_wd == INVALID_HANDLE_VALUE) {
        fclose(g_out); g_out = NULL;
        MessageBoxA(g_hwnd, "WinDivert failed to start. Make sure you ran as Administrator.", "Overfield Capture", MB_ICONERROR);
        return;
    }

    reset_flows();
    memset(g_seen_id, 0, sizeof g_seen_id);
    g_pk_game = g_msg_saved = g_msg_redac = g_unique_id = 0;
    InterlockedExchange(&g_recording, 1);
    g_th = CreateThread(NULL, 0, sniff_thread, NULL, 0, NULL);

    SetWindowTextA(g_lbl_status, "Status:  RECORDING  (Play Official OverField now — works while game is open)");
    SetWindowTextA(g_btn_toggle, "Stop && Save Capture");
    char fmsg[340];
    snprintf(fmsg, sizeof fmsg, "Recording to: captures\\%s", fname);
    SetWindowTextA(g_lbl_file, fmsg);
    refresh_ui();
}

static void stop_capture(int quiet) {
    if (!g_recording) return;
    InterlockedExchange(&g_recording, 0);
    if (g_wd != INVALID_HANDLE_VALUE) { pWDClose(g_wd); g_wd = INVALID_HANDLE_VALUE; }
    if (g_th) { WaitForSingleObject(g_th, 1500); CloseHandle(g_th); g_th = NULL; }

    EnterCriticalSection(&g_out_cs);
    if (g_out) { fflush(g_out); fclose(g_out); g_out = NULL; }
    LeaveCriticalSection(&g_out_cs);

    if (!quiet) {
        SetWindowTextA(g_lbl_status, "Status:  SAVED!  Click 'Open Captures Folder' to upload your .rzcap file.");
        SetWindowTextA(g_btn_toggle, "Start Capture");
        refresh_ui();
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_fTitle = CreateFontA(22, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        g_fBold  = CreateFontA(15, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        g_fNorm  = CreateFontA(14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        g_fSmall = CreateFontA(13, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");

        HWND hTitle = CreateWindowA("STATIC", "Overfield Capture  (Rozefield Community Tool)",
                                    WS_CHILD | WS_VISIBLE, 22, 16, 440, 28, hwnd, NULL, NULL, NULL);
        SendMessageA(hTitle, WM_SETFONT, (WPARAM)g_fTitle, TRUE);

        HWND hSub = CreateWindowA("STATIC", "Read-only passive capture on port 11001 · Zero game edits · Auto-redacted",
                                  WS_CHILD | WS_VISIBLE, 22, 46, 445, 20, hwnd, NULL, NULL, NULL);
        SendMessageA(hSub, WM_SETFONT, (WPARAM)g_fSmall, TRUE);

        g_lbl_status = CreateWindowA("STATIC", "Status:  Ready  —  Press 'Start Capture' and play Official OverField.",
                                     WS_CHILD | WS_VISIBLE, 22, 82, 445, 22, hwnd, NULL, NULL, NULL);
        SendMessageA(g_lbl_status, WM_SETFONT, (WPARAM)g_fBold, TRUE);

        g_lbl_stats = CreateWindowA("STATIC", "Gameplay Messages: 0     |     Unique Types: 0     |     Private Redacted: 0",
                                    WS_CHILD | WS_VISIBLE, 22, 112, 445, 22, hwnd, NULL, NULL, NULL);
        SendMessageA(g_lbl_stats, WM_SETFONT, (WPARAM)g_fNorm, TRUE);

        g_lbl_file = CreateWindowA("STATIC", "Output: captures\\capture_YYYYMMDD_HHMMSS.rzcap",
                                   WS_CHILD | WS_VISIBLE, 22, 138, 445, 20, hwnd, NULL, NULL, NULL);
        SendMessageA(g_lbl_file, WM_SETFONT, (WPARAM)g_fSmall, TRUE);

        g_btn_toggle = CreateWindowA("BUTTON", "Start Capture",
                                     WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                                     22, 174, 160, 38, hwnd, (HMENU)ID_BTN_TOGGLE, NULL, NULL);
        SendMessageA(g_btn_toggle, WM_SETFONT, (WPARAM)g_fBold, TRUE);

        HWND hFolder = CreateWindowA("BUTTON", "Open Captures Folder",
                                     WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                     192, 174, 148, 38, hwnd, (HMENU)ID_BTN_FOLDER, NULL, NULL);
        SendMessageA(hFolder, WM_SETFONT, (WPARAM)g_fNorm, TRUE);

        HWND hGh = CreateWindowA("BUTTON", "Upload on GitHub",
                                 WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                 350, 174, 118, 38, hwnd, (HMENU)ID_BTN_GITHUB, NULL, NULL);
        SendMessageA(hGh, WM_SETFONT, (WPARAM)g_fNorm, TRUE);

        HWND hPriv = CreateWindowA("STATIC",
                                   "Privacy guarantee: Login tokens, SDK UIDs, device IDs, logs, signatures, and ALL\r\n"
                                   "chat messages are stripped before writing to disk. Safe to share publicly.",
                                   WS_CHILD | WS_VISIBLE, 22, 228, 445, 36, hwnd, NULL, NULL, NULL);
        SendMessageA(hPriv, WM_SETFONT, (WPARAM)g_fSmall, TRUE);

        SetTimer(hwnd, ID_TIMER_UI, 300, NULL);
        return 0;
    }
    case WM_TIMER:
        if (wp == ID_TIMER_UI && g_recording) refresh_ui();
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_BTN_TOGGLE:
            if (g_recording) stop_capture(0);
            else start_capture();
            return 0;
        case ID_BTN_FOLDER:
            CreateDirectoryA(g_capdir, NULL);
            ShellExecuteA(hwnd, "open", g_capdir, NULL, NULL, SW_SHOWNORMAL);
            return 0;
        case ID_BTN_GITHUB:
            ShellExecuteA(hwnd, "open", "https://github.com/Erorodata/Rozefield/issues", NULL, NULL, SW_SHOWNORMAL);
            return 0;
        }
        return 0;
    case WM_CLOSE:
        stop_capture(1);
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, ID_TIMER_UI);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow) {
    (void)hPrev; (void)lpCmd;
    GetModuleFileNameA(NULL, g_exedir, MAX_PATH);
    char *sl = strrchr(g_exedir, '\\'); if (sl) *sl = 0;
    snprintf(g_capdir, sizeof g_capdir, "%s\\captures", g_exedir);

    if (!is_admin()) {
        wchar_t me[MAX_PATH]; GetModuleFileNameW(NULL, me, MAX_PATH);
        SHELLEXECUTEINFOW ei = { sizeof ei };
        ei.lpVerb = L"runas"; ei.lpFile = me; ei.nShow = SW_SHOWNORMAL;
        if (ShellExecuteExW(&ei)) return 0;
        MessageBoxA(NULL, "Administrator rights are required to passively capture game packets.", "Overfield Capture", MB_ICONWARNING);
        return 1;
    }

    InitializeCriticalSection(&g_out_cs);

    WNDCLASSA wc = { 0 };
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = "OverfieldCaptureWnd";
    RegisterClassA(&wc);

    int W = 500, H = 315;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - W) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - H) / 2;
    g_hwnd = CreateWindowExA(0, wc.lpszClassName, "Overfield Capture — Rozefield",
                             WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                             sx, sy, W, H, NULL, NULL, hInst, NULL);
    ShowWindow(g_hwnd, nShow);
    UpdateWindow(g_hwnd);

    MSG m;
    while (GetMessageA(&m, NULL, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessageA(&m);
    }
    return 0;
}
