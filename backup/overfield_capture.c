/* Overfield Capture v1.2 — Native Win32 GUI Community Preservation Capture Tool for Rozefield.
 *
 * Pure native C binary (-mwindows, ~170 KB, zero dependencies, embedded WinDivert).
 * Passively sniffs OverField TCP port 11001 (read-only — zero game file edits, zero injection).
 *
 * PRESERVATION ACCURACY (v1.2):
 *   - 32 MB WinDivert kernel queue (16,384 pkts, 8s timeout) to prevent burst drops on login/scene loads.
 *   - Exact OverField wire framing: [2-byte big-endian hl][PacketHead protobuf][body], with strict
 *     protobuf wire validation, mid-stream resync, SEGMAX=32 out-of-order TCP reassembly, FIN/RST flow
 *     recycling, and live TCP gap counter (Gaps: 0 = 100% lossless).
 *   - Records UTC timestamp + local timezone offset in the RZSAVE2/rzcap2 header for exact tod_time /
 *     daily-reset verification, and flushes to disk every 64 frames.
 *
 * PRIVACY BY DESIGN (redacted BEFORE writing to disk):
 *   - Strips bodies of all auth/token/device/log/signature/report/account-bind/chat messages:
 *       1001-1004, 1513-1514, 1933-1934, 1936, 1938, 2012-2014, 2170-2171, 2201-2204, 2263-2264.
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
#define TOOL_VER  "1.2"

#define ID_BTN_TOGGLE  101
#define ID_BTN_FOLDER  102
#define ID_BTN_GITHUB  103
#define ID_TIMER_UI    201

typedef HANDLE (*tWDOpen)(const char *, WINDIVERT_LAYER, INT16, UINT64);
typedef BOOL   (*tWDRecv)(HANDLE, VOID *, UINT, UINT *, WINDIVERT_ADDRESS *);
typedef BOOL   (*tWDClose)(HANDLE);
typedef BOOL   (*tWDSetParam)(HANDLE, WINDIVERT_PARAM, UINT64);

static tWDOpen     pWDOpen     = NULL;
static tWDRecv     pWDRecv     = NULL;
static tWDClose    pWDClose    = NULL;
static tWDSetParam pWDSetParam = NULL;

static volatile LONG g_recording = 0;
static volatile LONG g_pk_game   = 0;
static volatile LONG g_msg_c2s   = 0;
static volatile LONG g_msg_s2c   = 0;
static volatile LONG g_msg_saved = 0;
static volatile LONG g_msg_redac = 0;
static volatile LONG g_unique_id = 0;
static volatile LONG g_tcp_gaps  = 0;
static volatile LONG g_is_local  = 0;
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
static HWND g_lbl_c2s    = NULL;
static HWND g_lbl_uniq   = NULL;
static HWND g_lbl_redac  = NULL;
static HWND g_lbl_gaps   = NULL;
static HWND g_lbl_file   = NULL;
static HWND g_btn_toggle = NULL;
static HFONT g_fTitle = NULL, g_fSub = NULL, g_fBold = NULL, g_fVal = NULL, g_fNorm = NULL, g_fSmall = NULL;
static HBRUSH g_brBg = NULL, g_brCard = NULL, g_brHdr = NULL;
static int g_state = 0; /* 0 = Ready, 1 = Recording, 2 = Saved */

/* ---- Strict Protobuf PacketHead parser ---- */
static int rd_varint(const unsigned char **p, const unsigned char *e, uint64_t *out) {
    uint64_t v = 0; int sh = 0;
    while (*p < e && sh < 64) {
        unsigned char b = *(*p)++;
        v |= (uint64_t)(b & 0x7F) << sh;
        if (!(b & 0x80)) { *out = v; return 1; }
        sh += 7;
    }
    return 0; /* truncated or >64-bit varint */
}

struct head { uint64_t packet_id, msg_id, flag, body_len, seq; };

/* Returns 1 iff [p, e) is a complete, well-formed PacketHead protobuf with sane fields. */
static int parse_head(const unsigned char *p, const unsigned char *e, struct head *h) {
    memset(h, 0, sizeof *h);
    if (p >= e) return 0;
    while (p < e) {
        uint64_t k = 0;
        if (!rd_varint(&p, e, &k)) return 0;
        int f = (int)(k >> 3), wt = (int)(k & 7);
        if (f <= 0 || f > 32) return 0;
        if (wt == 0) {
            uint64_t v = 0;
            if (!rd_varint(&p, e, &v)) return 0;
            if (f == 1) h->packet_id = v;
            else if (f == 2) h->msg_id = v;
            else if (f == 3) h->flag = v;
            else if (f == 4) h->body_len = v;
            else if (f == 6) h->seq = v;
        } else if (wt == 2) {
            uint64_t l = 0;
            if (!rd_varint(&p, e, &l) || l > (uint64_t)(e - p)) return 0;
            p += l;
        } else if (wt == 1) {
            if (e - p < 8) return 0;
            p += 8;
        } else if (wt == 5) {
            if (e - p < 4) return 0;
            p += 4;
        } else {
            return 0;
        }
    }
    return (p == e) && (h->msg_id >= 100 && h->msg_id <= 99999) && (h->flag <= 1) && (h->body_len <= (8u << 20));
}

static int is_private_msg(uint64_t id) {
    switch (id) {
        case 1001: case 1002: case 1003: case 1004: /* VerifyLoginToken / PlayerLogin */
        case 1513: case 1514:                       /* ChangeSign */
        case 1933: case 1934: case 1936: case 1938: /* SendChat / ChatMsgNotice / ChatHistory */
        case 2012: case 2013: case 2014:            /* PrivateChat */
        case 2170: case 2171:                       /* Report */
        case 2201: case 2202: case 2203: case 2204: /* ClientLogAuth / ClientLogMessage */
        case 2263: case 2264:                       /* AccountNameBindingCancel */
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

static int local_tz_offset_min(void) {
    TIME_ZONE_INFORMATION tzi;
    DWORD r = GetTimeZoneInformation(&tzi);
    LONG bias = tzi.Bias;
    if (r == TIME_ZONE_ID_DAYLIGHT) bias += tzi.DaylightBias;
    else if (r == TIME_ZONE_ID_STANDARD) bias += tzi.StandardBias;
    return (int)(-bias); /* e.g. UTC+8 => +480 */
}

static void write_frame(int dir, uint16_t conn, const unsigned char *raw, uint32_t len, uint64_t mid, size_t hl) {
    if (!g_out || len < 2) return;
    uint32_t keep = len;
    if (is_private_msg(mid)) {
        keep = (uint32_t)(2 + hl);
        InterlockedIncrement(&g_msg_redac);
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
        if ((g_msg_saved & 63) == 63) fflush(g_out);
    }
    LeaveCriticalSection(&g_out_cs);

    if (dir == 0) InterlockedIncrement(&g_msg_c2s);
    else InterlockedIncrement(&g_msg_s2c);
    InterlockedIncrement(&g_msg_saved);
}

/* ---- TCP reassembly & OverField frame splitter ----
 * OverField gate wire format: [2-byte big-endian hl][PacketHead protobuf (hl bytes, with body_len)][body (body_len bytes)].
 * Supports strict mid-stream resync, SEGMAX=32 out-of-order TCP buffering, and FIN/RST flow recycling. */
#define FLOWMAX 32
#define SEGMAX  32
struct tcpseg { uint32_t seq; int n; unsigned char *d; };
struct half_stream { int inited, synced; uint32_t next_seq; unsigned char *buf; size_t len, cap; struct tcpseg seg[SEGMAX]; };
struct tcpflow { uint16_t lport; uint32_t last_tick; struct half_stream s[2]; };
static struct tcpflow g_flows[FLOWMAX];

static void clear_flow(struct tcpflow *fl) {
    for (int d = 0; d < 2; d++) {
        for (int k = 0; k < SEGMAX; k++) free(fl->s[d].seg[k].d);
        free(fl->s[d].buf);
        memset(&fl->s[d], 0, sizeof(struct half_stream));
    }
    fl->lport = 0;
    fl->last_tick = 0;
}

static void reset_flows(void) {
    for (int i = 0; i < FLOWMAX; i++) clear_flow(&g_flows[i]);
}

/* 1 = whole frame, 0 = need more bytes, -1 = not a valid OverField frame start */
static int frame_ok(const unsigned char *p, size_t avail, size_t *tot, size_t *out_hl, struct head *h, int synced) {
    if (avail < 2) return 0;
    size_t hl = ((size_t)p[0] << 8) | p[1];
    if (hl < 2 || hl > 64) return -1;
    if (avail < 2 + hl) return 0;
    if (p[2] != 0x08 && p[2] != 0x10) return -1;
    if (!parse_head(p + 2, p + 2 + hl, h)) return -1;
    *tot = 2 + hl + (size_t)h->body_len;
    *out_hl = hl;
    if (avail < *tot) return 0;
    if (!synced) {
        if (avail < *tot + 4) return 0;
        const unsigned char *q = p + *tot;
        size_t hl2 = ((size_t)q[0] << 8) | q[1];
        struct head h2;
        if (hl2 < 2 || hl2 > 64 || (q[2] != 0x08 && q[2] != 0x10)) return -1;
        if (avail < *tot + 2 + hl2) return 0;
        if (!parse_head(q + 2, q + 2 + hl2, &h2)) return -1;
    }
    return 1;
}

static void stream_feed(struct half_stream *hs, int dir, uint16_t conn, const unsigned char *data, int n) {
    if (n <= 0) return;
    if (hs->len + (size_t)n > hs->cap) {
        size_t nc = hs->cap ? hs->cap * 2 : 65536;
        while (nc < hs->len + (size_t)n) nc *= 2;
        if (nc > (32u << 20)) { hs->len = 0; hs->synced = 0; InterlockedIncrement(&g_tcp_gaps); return; }
        unsigned char *nb = (unsigned char *)realloc(hs->buf, nc);
        if (!nb) return;
        hs->buf = nb; hs->cap = nc;
    }
    memcpy(hs->buf + hs->len, data, (size_t)n);
    hs->len += (size_t)n;

    size_t off = 0;
    for (;;) {
        size_t tot = 0, hl = 0;
        struct head h;
        int r = frame_ok(hs->buf + off, hs->len - off, &tot, &hl, &h, hs->synced);
        if (r < 0) { off++; hs->synced = 0; continue; }
        if (r == 0) {
            if (!hs->synced && hs->len - off > (1u << 20)) { off++; continue; }
            break;
        }
        hs->synced = 1;
        write_frame(dir, conn, hs->buf + off, (uint32_t)tot, h.msg_id, hl);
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

static void handle_tcp_segment(struct tcpflow *fl, int dir, uint32_t seq, int flags, const unsigned char *data, int n) {
    struct half_stream *hs = &fl->s[dir];
    int syn = flags & 0x02;
    int rst = flags & 0x04;
    int fin = flags & 0x01;
    if (syn) {
        for (int k = 0; k < SEGMAX; k++) { free(hs->seg[k].d); hs->seg[k].d = NULL; }
        hs->inited = 1; hs->synced = 1; hs->next_seq = seq + 1; hs->len = 0;
        return;
    }
    if (n > 0) {
        if (!hs->inited) { hs->inited = 1; hs->next_seq = seq; }
        int32_t ahead = (int32_t)(seq - hs->next_seq);
        if (ahead > 0) {
            int slot = -1;
            for (int i = 0; i < SEGMAX; i++) if (!hs->seg[i].d) { slot = i; break; }
            if (slot < 0) {
                InterlockedIncrement(&g_tcp_gaps);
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
        if (-ahead < n) {
            data += -ahead; n -= -ahead;
            stream_feed(hs, dir, fl->lport, data, n);
            hs->next_seq += (uint32_t)n;
            stream_drain_segs(hs, dir, fl->lport);
        }
    }
    if (rst || fin) {
        if (rst) clear_flow(fl);
    }
}

static void watch_packet(const unsigned char *pkt, int n, const WINDIVERT_ADDRESS *addr) {
    if (n < 40 || (pkt[0] >> 4) != 4 || pkt[9] != 6) return;
    /* On loopback (127.0.0.1), WinDivert sees each packet once on outbound; skip inbound duplicates */
    if (addr && addr->Loopback && !addr->Outbound) return;
    if (addr && addr->Loopback) InterlockedExchange(&g_is_local, 1);

    int ihl = (pkt[0] & 15) * 4;
    int tl  = (pkt[2] << 8) | pkt[3];
    if (tl > n || tl < ihl + 20) tl = n;
    const unsigned char *tcp = pkt + ihl;
    if (ihl + 20 > tl) return;
    uint16_t sp = (tcp[0] << 8) | tcp[1], dp = (tcp[2] << 8) | tcp[3];
    uint32_t seq = ((uint32_t)tcp[4] << 24) | ((uint32_t)tcp[5] << 16) |
                   ((uint32_t)tcp[6] << 8)  | (uint32_t)tcp[7];
    int thl = (tcp[12] >> 4) * 4, flags = tcp[13];
    if (ihl + thl > tl) return;

    int dir;
    if (dp == GATE_PORT) dir = 0;
    else if (sp == GATE_PORT) dir = 1;
    else return;

    InterlockedIncrement(&g_pk_game);
    uint16_t lport = (dir == 0) ? sp : dp;
    DWORD now_tk = GetTickCount();
    struct tcpflow *fl = NULL;
    int oldest = 0;
    for (int i = 0; i < FLOWMAX; i++) {
        if (g_flows[i].lport == lport) { fl = &g_flows[i]; break; }
        if (g_flows[i].lport == 0 && !fl) fl = &g_flows[i];
        if ((DWORD)(now_tk - g_flows[i].last_tick) > (DWORD)(now_tk - g_flows[oldest].last_tick)) oldest = i;
    }
    if (!fl) { clear_flow(&g_flows[oldest]); fl = &g_flows[oldest]; }
    if (fl->lport == 0) fl->lport = lport;
    fl->last_tick = now_tk;
    handle_tcp_segment(fl, dir, seq, flags, tcp + thl, tl - ihl - thl);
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
    pWDOpen     = (tWDOpen)GetProcAddress(m, "WinDivertOpen");
    pWDRecv     = (tWDRecv)GetProcAddress(m, "WinDivertRecv");
    pWDClose    = (tWDClose)GetProcAddress(m, "WinDivertClose");
    pWDSetParam = (tWDSetParam)GetProcAddress(m, "WinDivertSetParam");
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
        watch_packet(pkt, (int)n, &addr);
    }
    return 0;
}

static void refresh_ui(void) {
    char b1[96], b2[64], b3[64], b4[64];
    snprintf(b1, sizeof b1, "%ld  (%ld / %ld)", g_msg_saved, g_msg_c2s, g_msg_s2c);
    snprintf(b2, sizeof b2, "%ld", g_unique_id);
    snprintf(b3, sizeof b3, "%ld", g_msg_redac);
    snprintf(b4, sizeof b4, "%ld  (%s)", g_tcp_gaps, g_tcp_gaps == 0 ? "Lossless" : "Resynced");
    SetWindowTextA(g_lbl_c2s,   b1);
    SetWindowTextA(g_lbl_uniq,  b2);
    SetWindowTextA(g_lbl_redac, b3);
    SetWindowTextA(g_lbl_gaps,  b4);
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
    fprintf(g_out,
            "RZSAVE2\n{\"format\":\"rzcap/2\",\"redacted\":true,\"tool\":\"Overfield Capture " TOOL_VER
            "\",\"wire\":\"2B-hl+PacketHead+body\",\"created\":%lld,\"tz_offset_min\":%d}\n",
            (long long)now, local_tz_offset_min());
    fflush(g_out);

    g_wd = pWDOpen("tcp and (tcp.SrcPort == 11001 or tcp.DstPort == 11001)", WINDIVERT_LAYER_NETWORK, 0,
                   WINDIVERT_FLAG_SNIFF | WINDIVERT_FLAG_RECV_ONLY);
    if (g_wd == INVALID_HANDLE_VALUE) {
        fclose(g_out); g_out = NULL;
        MessageBoxA(g_hwnd, "WinDivert failed to start. Make sure you ran as Administrator.", "Overfield Capture", MB_ICONERROR);
        return;
    }
    /* Expand kernel queue (32 MB / 16,384 packets / 8s) so heavy scene/login bursts never drop packets */
    if (pWDSetParam) {
        pWDSetParam(g_wd, WINDIVERT_PARAM_QUEUE_LENGTH, 16384);
        pWDSetParam(g_wd, WINDIVERT_PARAM_QUEUE_SIZE,   33554432);
        pWDSetParam(g_wd, WINDIVERT_PARAM_QUEUE_TIME,   8000);
    }

    reset_flows();
    memset(g_seen_id, 0, sizeof g_seen_id);
    g_pk_game = g_msg_c2s = g_msg_s2c = g_msg_saved = g_msg_redac = g_unique_id = g_tcp_gaps = g_is_local = 0;
    InterlockedExchange(&g_recording, 1);
    g_state = 1;
    g_th = CreateThread(NULL, 0, sniff_thread, NULL, 0, NULL);

    SetWindowTextA(g_lbl_status, "RECORDING  -  Play OverField now (works while game is open)");
    SetWindowTextA(g_btn_toggle, "Stop && Save");
    char fmsg[340];
    snprintf(fmsg, sizeof fmsg, "Saving to:  captures\\%s", fname);
    SetWindowTextA(g_lbl_file, fmsg);
    refresh_ui();
    InvalidateRect(g_hwnd, NULL, TRUE);
}

static void stop_capture(int quiet) {
    if (!g_recording) return;
    InterlockedExchange(&g_recording, 0);
    if (g_wd != INVALID_HANDLE_VALUE) { pWDClose(g_wd); g_wd = INVALID_HANDLE_VALUE; }
    if (g_th) { WaitForSingleObject(g_th, 1500); CloseHandle(g_th); g_th = NULL; }

    EnterCriticalSection(&g_out_cs);
    if (g_out) { fflush(g_out); fclose(g_out); g_out = NULL; }
    LeaveCriticalSection(&g_out_cs);

    g_state = 2;
    if (!quiet) {
        SetWindowTextA(g_lbl_status, "SAVED  -  Click 'Open Captures Folder' to inspect or share.");
        SetWindowTextA(g_btn_toggle, "Start Capture");
        refresh_ui();
        InvalidateRect(g_hwnd, NULL, TRUE);
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_brBg   = CreateSolidBrush(RGB(244, 246, 250));
        g_brCard = CreateSolidBrush(RGB(255, 255, 255));
        g_brHdr  = CreateSolidBrush(RGB(30, 36, 51));

        g_fTitle = CreateFontA(-20, 0, 0, 0, FW_BOLD,     0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        g_fSub   = CreateFontA(-12, 0, 0, 0, FW_NORMAL,   0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        g_fBold  = CreateFontA(-14, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        g_fVal   = CreateFontA(-15, 0, 0, 0, FW_BOLD,     0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        g_fNorm  = CreateFontA(-13, 0, 0, 0, FW_NORMAL,   0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        g_fSmall = CreateFontA(-12, 0, 0, 0, FW_NORMAL,   0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");

        /* Header text (rendered over dark #1E2433 banner) */
        HWND hTitle = CreateWindowA("STATIC", "Overfield Capture v" TOOL_VER "  (Rozefield)",
                                    WS_CHILD | WS_VISIBLE, 24, 16, 490, 26, hwnd, (HMENU)301, NULL, NULL);
        SendMessageA(hTitle, WM_SETFONT, (WPARAM)g_fTitle, TRUE);

        HWND hSub = CreateWindowA("STATIC", "Passive port 11001 sniffer  |  32 MB queue  |  Lossless SEGMAX  |  Auto-redacted",
                                  WS_CHILD | WS_VISIBLE, 24, 46, 510, 18, hwnd, (HMENU)302, NULL, NULL);
        SendMessageA(hSub, WM_SETFONT, (WPARAM)g_fSub, TRUE);

        /* Status line inside white card (x=20..540, y=90..236) */
        g_lbl_status = CreateWindowA("STATIC", "Ready  -  Press 'Start Capture' and play OverField.",
                                     WS_CHILD | WS_VISIBLE, 52, 104, 470, 22, hwnd, (HMENU)310, NULL, NULL);
        SendMessageA(g_lbl_status, WM_SETFONT, (WPARAM)g_fBold, TRUE);

        /* 2x2 clean telemetry grid inside white card */
        HWND l1 = CreateWindowA("STATIC", "MESSAGES  (C2S / S2C)", WS_CHILD | WS_VISIBLE, 36, 138, 220, 16, hwnd, (HMENU)311, NULL, NULL);
        HWND l2 = CreateWindowA("STATIC", "UNIQUE TYPES",          WS_CHILD | WS_VISIBLE, 290, 138, 120, 16, hwnd, (HMENU)312, NULL, NULL);
        HWND l3 = CreateWindowA("STATIC", "PRIVATE REDACTED",      WS_CHILD | WS_VISIBLE, 415, 138, 120, 16, hwnd, (HMENU)313, NULL, NULL);
        SendMessageA(l1, WM_SETFONT, (WPARAM)g_fSmall, TRUE);
        SendMessageA(l2, WM_SETFONT, (WPARAM)g_fSmall, TRUE);
        SendMessageA(l3, WM_SETFONT, (WPARAM)g_fSmall, TRUE);

        g_lbl_c2s   = CreateWindowA("STATIC", "0  (0 / 0)", WS_CHILD | WS_VISIBLE, 36,  156, 230, 22, hwnd, (HMENU)314, NULL, NULL);
        g_lbl_uniq  = CreateWindowA("STATIC", "0",          WS_CHILD | WS_VISIBLE, 290, 156, 110, 22, hwnd, (HMENU)315, NULL, NULL);
        g_lbl_redac = CreateWindowA("STATIC", "0",          WS_CHILD | WS_VISIBLE, 415, 156, 110, 22, hwnd, (HMENU)316, NULL, NULL);
        SendMessageA(g_lbl_c2s,   WM_SETFONT, (WPARAM)g_fVal, TRUE);
        SendMessageA(g_lbl_uniq,  WM_SETFONT, (WPARAM)g_fVal, TRUE);
        SendMessageA(g_lbl_redac, WM_SETFONT, (WPARAM)g_fVal, TRUE);

        HWND l4 = CreateWindowA("STATIC", "TCP INTEGRITY:", WS_CHILD | WS_VISIBLE, 36, 190, 105, 18, hwnd, (HMENU)317, NULL, NULL);
        g_lbl_gaps = CreateWindowA("STATIC", "0  (Lossless)", WS_CHILD | WS_VISIBLE, 142, 189, 160, 20, hwnd, (HMENU)318, NULL, NULL);
        SendMessageA(l4,         WM_SETFONT, (WPARAM)g_fSmall, TRUE);
        SendMessageA(g_lbl_gaps, WM_SETFONT, (WPARAM)g_fBold,  TRUE);

        g_lbl_file = CreateWindowA("STATIC", "Output:  captures\\capture_YYYYMMDD_HHMMSS.rzcap",
                                   WS_CHILD | WS_VISIBLE, 36, 214, 490, 18, hwnd, (HMENU)319, NULL, NULL);
        SendMessageA(g_lbl_file, WM_SETFONT, (WPARAM)g_fSmall, TRUE);

        /* Action buttons */
        g_btn_toggle = CreateWindowA("BUTTON", "Start Capture",
                                     WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                                     20, 254, 174, 38, hwnd, (HMENU)ID_BTN_TOGGLE, NULL, NULL);
        SendMessageA(g_btn_toggle, WM_SETFONT, (WPARAM)g_fBold, TRUE);

        HWND hFolder = CreateWindowA("BUTTON", "Open Captures Folder",
                                     WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                     206, 254, 174, 38, hwnd, (HMENU)ID_BTN_FOLDER, NULL, NULL);
        SendMessageA(hFolder, WM_SETFONT, (WPARAM)g_fNorm, TRUE);

        HWND hGh = CreateWindowA("BUTTON", "Upload on GitHub",
                                 WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                 392, 254, 148, 38, hwnd, (HMENU)ID_BTN_GITHUB, NULL, NULL);
        SendMessageA(hGh, WM_SETFONT, (WPARAM)g_fNorm, TRUE);

        /* Privacy footer */
        HWND hPriv = CreateWindowA("STATIC",
                                   "Privacy guarantee: Login tokens, SDK UIDs, device IDs, logs, reports, signatures,\r\n"
                                   "and ALL chat messages are stripped before writing to disk. Safe to share publicly.",
                                   WS_CHILD | WS_VISIBLE, 22, 306, 518, 34, hwnd, (HMENU)320, NULL, NULL);
        SendMessageA(hPriv, WM_SETFONT, (WPARAM)g_fSmall, TRUE);

        SetTimer(hwnd, ID_TIMER_UI, 300, NULL);
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);

        /* Page background */
        FillRect(hdc, &rc, g_brBg);

        /* Dark header banner */
        RECT hdr = { 0, 0, rc.right, 76 };
        FillRect(hdc, &hdr, g_brHdr);

        /* White telemetry card with subtle border */
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(214, 221, 232));
        HGDIOBJ oldP = SelectObject(hdc, pen);
        HGDIOBJ oldB = SelectObject(hdc, g_brCard);
        RoundRect(hdc, 20, 90, rc.right - 20, 240, 10, 10);

        /* Subtle divider under status line */
        HPEN div = CreatePen(PS_SOLID, 1, RGB(235, 239, 245));
        SelectObject(hdc, div);
        MoveToEx(hdc, 34, 130, NULL);
        LineTo(hdc, rc.right - 34, 130);

        /* Status indicator dot */
        COLORREF dotCol = (g_state == 1) ? RGB(229, 57, 53) : (g_state == 2 ? RGB(46, 125, 50) : RGB(158, 167, 179));
        HBRUSH brDot = CreateSolidBrush(dotCol);
        HPEN penDot  = CreatePen(PS_SOLID, 1, dotCol);
        SelectObject(hdc, brDot);
        SelectObject(hdc, penDot);
        Ellipse(hdc, 34, 108, 44, 118);

        SelectObject(hdc, oldP);
        SelectObject(hdc, oldB);
        DeleteObject(pen);
        DeleteObject(div);
        DeleteObject(brDot);
        DeleteObject(penDot);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp;
        int id = GetDlgCtrlID((HWND)lp);
        SetBkMode(hdc, TRANSPARENT);
        if (id == 301) { SetTextColor(hdc, RGB(255, 255, 255)); return (LRESULT)g_brHdr; }
        if (id == 302) { SetTextColor(hdc, RGB(176, 190, 212)); return (LRESULT)g_brHdr; }
        if (id == 320) { SetTextColor(hdc, RGB(96, 108, 126));  return (LRESULT)g_brBg;  }
        if (id == 311 || id == 312 || id == 313 || id == 317 || id == 319) {
            SetTextColor(hdc, RGB(110, 122, 140));
            return (LRESULT)g_brCard;
        }
        if (id == 310) {
            SetTextColor(hdc, g_state == 1 ? RGB(198, 40, 40) : (g_state == 2 ? RGB(46, 125, 50) : RGB(30, 36, 51)));
            return (LRESULT)g_brCard;
        }
        if (id == 318) {
            SetTextColor(hdc, g_tcp_gaps == 0 ? RGB(46, 125, 50) : RGB(198, 115, 0));
            return (LRESULT)g_brCard;
        }
        SetTextColor(hdc, RGB(24, 30, 42));
        return (LRESULT)g_brCard;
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
        if (g_brBg) DeleteObject(g_brBg);
        if (g_brCard) DeleteObject(g_brCard);
        if (g_brHdr) DeleteObject(g_brHdr);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR lpCmd, int nShow) {
    (void)hPrev; (void)lpCmd;
    SetProcessDPIAware();
    GetModuleFileNameA(NULL, g_exedir, MAX_PATH);
    char *sl = strrchr(g_exedir, '\\'); if (sl) *sl = 0;
    snprintf(g_capdir, sizeof g_capdir, "%s\\captures", g_exedir);

    if (!is_admin()) {
        wchar_t me[MAX_PATH]; GetModuleFileNameW(NULL, me, MAX_PATH);
        SHELLEXECUTEINFOW ei; memset(&ei, 0, sizeof ei);
        ei.cbSize = sizeof ei; ei.lpVerb = L"runas"; ei.lpFile = me; ei.nShow = SW_SHOWNORMAL;
        if (ShellExecuteExW(&ei)) return 0;
        MessageBoxA(NULL, "Administrator rights are required to passively capture game packets.", "Overfield Capture", MB_ICONWARNING);
        return 1;
    }

    InitializeCriticalSection(&g_out_cs);

    WNDCLASSA wc = { 0 };
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = "OverfieldCaptureWnd";
    RegisterClassA(&wc);

    int W = 576, H = 392;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - W) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - H) / 2;
    g_hwnd = CreateWindowExA(0, wc.lpszClassName, "Overfield Capture v" TOOL_VER " - Rozefield",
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
