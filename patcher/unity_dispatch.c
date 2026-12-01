/* Overfield Patcher: the game's built-in dispatch address in launcher_Data\data.unity3d.
 *
 * data.unity3d is a UnityFS bundle (Unity 2021.3, LZ4HC blocks). Its InitConfigAsset holds the official dispatch
 * address "http://dsp-global-of.inutan.com:18881". A Rozefield copy points it at "http://127.0.0.1:18881" (the
 * Rozefield link in the game folder serves that address and carries it to the chosen server), so the game never needs
 * the address lookup (port 80) to find its dispatch and can never fall through to the official one.
 * Same change as devtools/patch_client_dispatch.py (UnityPy), done here without Python:
 *   - only the blocks that hold the changed bytes are written again (stored, not compressed); every other block is
 *     copied as it is, so the file stays about the same size
 *   - the string gets shorter, so the rest of that one object moves up and its size in the object table is lowered
 *     (the object keeps its place; the bytes after it are unused)
 * Plain C (stdio/stdlib/string), so it is also built and tested on Linux (patcher/test_dispatch.c).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "unity_dispatch.h"

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint64_t be64(const uint8_t *p) { return (uint64_t)be32(p) << 32 | be32(p + 4); }
static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static void wbe32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void wbe64(uint8_t *p, uint64_t v) { wbe32(p, (uint32_t)(v >> 32)); wbe32(p + 4, (uint32_t)v); }
static void wbe16(uint8_t *p, uint16_t v) { p[0] = v >> 8; p[1] = (uint8_t)v; }
static uint32_t le32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t le64(const uint8_t *p) { return le32(p) | (uint64_t)le32(p + 4) << 32; }
static void wle32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

/* LZ4 block format (Unity's LZ4 and LZ4HC blocks) */
static int lz4_dec(const uint8_t *s, size_t sn, uint8_t *d, size_t dn) {
    size_t i = 0, o = 0;
    while (i < sn) {
        unsigned tok = s[i++]; size_t lit = tok >> 4;
        if (lit == 15) { unsigned b; do { if (i >= sn) return -1; b = s[i++]; lit += b; } while (b == 255); }
        if (i + lit > sn || o + lit > dn) return -1;
        memcpy(d + o, s + i, lit); i += lit; o += lit;
        if (i >= sn) break;                                   /* last sequence has literals only */
        if (i + 2 > sn) return -1;
        size_t off = s[i] | (size_t)s[i + 1] << 8; i += 2;
        if (!off || off > o) return -1;
        size_t ml = tok & 15;
        if (ml == 15) { unsigned b; do { if (i >= sn) return -1; b = s[i++]; ml += b; } while (b == 255); }
        ml += 4;
        if (o + ml > dn) return -1;
        for (size_t k = 0; k < ml; k++, o++) d[o] = d[o - off];   /* may overlap: byte by byte */
    }
    return o == dn ? 0 : -1;
}
static int unpack(int comp, const uint8_t *s, size_t sn, uint8_t *d, size_t dn) {
    if (comp == 0) { if (sn != dn) return -1; memcpy(d, s, dn); return 0; }
    if (comp == 2 || comp == 3) return lz4_dec(s, sn, d, dn);
    return -2;   /* LZMA / other: not used by this game */
}
#ifdef _WIN32
#include <windows.h>
static FILE *xfopen(const char *utf8, const char *mode) {   /* paths are UTF-8: folders with any letters work */
    wchar_t w[1024], m[8]; if (!MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, 1024)) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, mode, -1, m, 8); return _wfopen(w, m);
}
#else
#define xfopen fopen
#endif
static uint8_t *read_file(const char *path, size_t *n) {
    FILE *f = xfopen(path, "rb"); if (!f) return NULL;
    if (fseek(f, 0, SEEK_END)) { fclose(f); return NULL; }
    long long sz =
#ifdef _WIN32
        _ftelli64(f);
#else
        ftello(f);
#endif
    if (sz < 0) { fclose(f); return NULL; }
    rewind(f);
    uint8_t *b = (uint8_t *)malloc((size_t)sz + 1); if (!b) { fclose(f); return NULL; }
    if (fread(b, 1, (size_t)sz, f) != (size_t)sz) { free(b); fclose(f); return NULL; }
    fclose(f); *n = (size_t)sz; return b;
}
static size_t find(const uint8_t *h, size_t hn, const uint8_t *nd, size_t nn, size_t from) {
    if (nn > hn) return (size_t)-1;
    for (size_t i = from; i + nn <= hn; i++) if (h[i] == nd[0] && !memcmp(h + i, nd, nn)) return i;
    return (size_t)-1;
}
#define FAIL(code, msg) do { snprintf(err, errsz, "%s", msg); rc = code; goto out; } while (0)

int rz_patch_dispatch(const char *in, const char *outp, const char *oldurl, const char *newurl, char *err, int errsz) {
    int rc = RZD_ERR; size_t n = 0; uint8_t *f = NULL, *bi = NULL, *U = NULL, *nbi = NULL, *touched = NULL;
    uint64_t *uoff = NULL, *coff = NULL; FILE *o = NULL;
    err[0] = 0;
    size_t ol = strlen(oldurl), nl = strlen(newurl);
    if (nl > ol) { snprintf(err, errsz, "the new address is longer than the old one"); return RZD_ERR; }
    f = read_file(in, &n);
    if (!f) FAIL(RZD_ERR, "can't read data.unity3d");
    if (n < 64 || memcmp(f, "UnityFS", 8)) FAIL(RZD_ERR, "data.unity3d is not a UnityFS file");
    uint32_t ver = be32(f + 8); size_t p = 12;
    if (ver < 6 || ver > 8) FAIL(RZD_ERR, "unknown UnityFS version");
    p += strlen((char *)f + p) + 1; p += strlen((char *)f + p) + 1;     /* "5.x.x", engine version */
    if (p + 20 > n) FAIL(RZD_ERR, "data.unity3d header is cut short");
    size_t sizeat = p; uint32_t cbi = be32(f + p + 8), ubi = be32(f + p + 12), flags = be32(f + p + 16);
    size_t hdr_end = p + 20;
    if (ver >= 7) hdr_end = (hdr_end + 15) & ~(size_t)15;
    int at_end = (flags & 0x80) != 0;
    size_t bipos = at_end ? n - cbi : hdr_end;
    if (bipos + cbi > n) FAIL(RZD_ERR, "data.unity3d block list is cut short");
    bi = (uint8_t *)malloc(ubi + 1);
    if (!bi || unpack(flags & 0x3F, f + bipos, cbi, bi, ubi)) FAIL(RZD_ERR, "can't read the data.unity3d block list");
    size_t data0 = at_end ? hdr_end : bipos + cbi;
    if (flags & 0x200) data0 = (data0 + 15) & ~(size_t)15;
    /* blocks and nodes */
    size_t q = 16; uint32_t nb = be32(bi + q); q += 4;
    if (q + (size_t)nb * 10 + 4 > ubi) FAIL(RZD_ERR, "data.unity3d block list is damaged");
    uoff = (uint64_t *)calloc(nb + 1, 8); coff = (uint64_t *)calloc(nb + 1, 8); touched = (uint8_t *)calloc(nb, 1);
    if (!uoff || !coff || !touched) FAIL(RZD_ERR, "out of memory");
    size_t blk0 = q;
    for (uint32_t i = 0; i < nb; i++) { uoff[i + 1] = uoff[i] + be32(bi + q); coff[i + 1] = coff[i] + be32(bi + q + 4); q += 10; }
    if (data0 + coff[nb] > n - (at_end ? cbi : 0)) FAIL(RZD_ERR, "data.unity3d is cut short");
    uint32_t nn = be32(bi + q); q += 4;
    /* decompress up to the end of the last serialized file (the large .resS media at the end are not needed) */
    uint64_t limit = 0; size_t nodes_at = q;
    for (uint32_t i = 0; i < nn; i++) {
        if (q + 20 > ubi) FAIL(RZD_ERR, "data.unity3d node list is damaged");
        uint64_t off = be64(bi + q), sz = be64(bi + q + 8); uint32_t fl = be32(bi + q + 16); q += 20;
        q += strlen((char *)bi + q) + 1;
        if ((fl & 4) && off + sz > limit) limit = off + sz;
    }
    uint32_t nblk = 0; while (nblk < nb && uoff[nblk] < limit) nblk++;
    U = (uint8_t *)malloc((size_t)uoff[nblk] + 1);
    if (!U) FAIL(RZD_ERR, "out of memory");
    for (uint32_t i = 0; i < nblk; i++) {
        uint16_t bf = be16(bi + blk0 + i * 10 + 8);
        int r = unpack(bf & 0x3F, f + data0 + coff[i], (size_t)(coff[i + 1] - coff[i]), U + uoff[i], (size_t)(uoff[i + 1] - uoff[i]));
        if (r) FAIL(RZD_ERR, r == -2 ? "data.unity3d uses a compression this tool can't read" : "data.unity3d block is damaged");
    }
    size_t un = (size_t)uoff[nblk];
    /* the address, as a serialized string: int32 length + bytes */
    uint8_t *pat = (uint8_t *)malloc(ol + 4); wle32(pat, (uint32_t)ol); memcpy(pat + 4, oldurl, ol);
    size_t at = find(U, un, pat, ol + 4, 0);
    if (at == (size_t)-1) {
        uint8_t *np = (uint8_t *)malloc(nl + 4); wle32(np, (uint32_t)nl); memcpy(np + 4, newurl, nl);
        size_t a2 = find(U, un, np, nl + 4, 0); free(np); free(pat);
        if (a2 != (size_t)-1) FAIL(RZD_ALREADY, "already set");
        FAIL(RZD_ERR, "the game's dispatch address was not found (another game build?)");
    }
    if (find(U, un, pat, ol + 4, at + 1) != (size_t)-1) { free(pat); FAIL(RZD_ERR, "the dispatch address appears twice (unknown game build)"); }
    free(pat);
    /* which serialized file (node) holds it */
    q = nodes_at; uint64_t noff = 0, nsz = 0; int found = 0;
    for (uint32_t i = 0; i < nn; i++) {
        uint64_t off = be64(bi + q), sz = be64(bi + q + 8); uint32_t fl = be32(bi + q + 16); q += 20; q += strlen((char *)bi + q) + 1;
        if ((fl & 4) && at >= off && at < off + sz) { noff = off; nsz = sz; found = 1; }
    }
    if (!found) FAIL(RZD_ERR, "the dispatch address is outside the game's data files");
    uint8_t *sf = U + noff;
    if (nsz < 48 || be32(sf + 8) < 22) FAIL(RZD_ERR, "unsupported data file version (needs Unity 2021)");
    uint32_t msize = be32(sf + 20); uint64_t doff = be64(sf + 32); int big = sf[16] != 0;
    if (big) FAIL(RZD_ERR, "big-endian data file");
    if (48 + (uint64_t)msize > nsz) FAIL(RZD_ERR, "data file header is damaged");
    /* the object that holds the address: its record in the object table (pathID i64, byteStart u64, byteSize u32,
       typeID i32), found as the one record whose byte range holds the address */
    uint64_t rel = at - noff; size_t rec = 0; int nrec = 0;
    for (size_t k = 48; k + 24 <= 48 + (size_t)msize; k += 4) {
        uint64_t bs = le64(sf + k + 8); uint32_t sz = le32(sf + k + 16);
        if (sz == 0 || sz > (1u << 20)) continue;
        if (doff + bs <= rel && rel + ol + 4 <= doff + bs + sz) { rec = k; nrec++; }
    }
    if (nrec != 1) FAIL(RZD_ERR, "can't find the game's settings object in data.unity3d");
    uint64_t ostart = doff + le64(sf + rec + 8); uint32_t osz = le32(sf + rec + 16);
    size_t oldpad = (4 + ol + 3) & ~(size_t)3, newpad = (4 + nl + 3) & ~(size_t)3, delta = oldpad - newpad;
    uint8_t *s = sf + rel; size_t tail = (size_t)(ostart + osz - (rel + oldpad));
    memmove(s + newpad, s + oldpad, tail);
    memset(s + newpad + tail, 0, delta);
    wle32(s, (uint32_t)nl); memcpy(s + 4, newurl, nl); memset(s + 4 + nl, 0, newpad - 4 - nl);
    wle32(sf + rec + 16, (uint32_t)(osz - delta));
    /* blocks to write again */
    uint64_t r0[2] = {noff + ostart, noff + rec + 16}, r1[2] = {noff + ostart + osz, noff + rec + 20};
    for (uint32_t i = 0; i < nblk; i++) for (int k = 0; k < 2; k++) if (uoff[i] < r1[k] && uoff[i + 1] > r0[k]) touched[i] = 1;
    /* new block list: stored blocks for the touched ones; the list itself is written uncompressed */
    nbi = (uint8_t *)malloc(ubi); memcpy(nbi, bi, ubi);
    for (uint32_t i = 0; i < nb; i++) if (touched[i]) {
        uint8_t *e = nbi + blk0 + i * 10; wbe32(e + 4, be32(e)); wbe16(e + 8, (uint16_t)(be16(e + 8) & ~0x3F));
    }
    uint64_t total = 0;
    {   /* layout: header, [block list], [pad 16], blocks, [block list at end] */
        size_t h = hdr_end; uint64_t d0 = at_end ? h : h + ubi;
        if (flags & 0x200) d0 = (d0 + 15) & ~(uint64_t)15;
        uint64_t body = 0; for (uint32_t i = 0; i < nb; i++) body += touched[i] ? uoff[i + 1] - uoff[i] : coff[i + 1] - coff[i];
        total = d0 + body + (at_end ? ubi : 0);
        uint8_t *hd = (uint8_t *)calloc(1, h); memcpy(hd, f, sizeat);
        wbe64(hd + sizeat, total); wbe32(hd + sizeat + 8, ubi); wbe32(hd + sizeat + 12, ubi); wbe32(hd + sizeat + 16, flags & ~0x3Fu);
        o = xfopen(outp, "wb"); if (!o) { free(hd); FAIL(RZD_ERR, "can't write the new data.unity3d"); }
        int ok = fwrite(hd, 1, h, o) == h; free(hd);
        uint64_t pos = h;
        if (!at_end) { ok = ok && fwrite(nbi, 1, ubi, o) == ubi; pos += ubi; }
        static const uint8_t zero[16] = {0};
        while (pos < d0) { ok = ok && fwrite(zero, 1, 1, o) == 1; pos++; }
        for (uint32_t i = 0; i < nb && ok; i++) {
            if (touched[i]) ok = fwrite(U + uoff[i], 1, (size_t)(uoff[i + 1] - uoff[i]), o) == uoff[i + 1] - uoff[i];
            else ok = fwrite(f + data0 + coff[i], 1, (size_t)(coff[i + 1] - coff[i]), o) == coff[i + 1] - coff[i];
        }
        if (at_end) ok = ok && fwrite(nbi, 1, ubi, o) == ubi;
        if (fclose(o)) ok = 0;
        o = NULL;
        if (!ok) FAIL(RZD_ERR, "writing the new data.unity3d failed (disk full?)");
    }
    rc = RZD_OK;
out:
    if (o) fclose(o);
    free(f); free(bi); free(U); free(nbi); free(touched); free(uoff); free(coff);
    return rc;
}
