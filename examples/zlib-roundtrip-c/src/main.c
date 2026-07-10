/*
 * Pure-C zlib round-trip diagnostic.
 *
 * Mirrors the six test cases in ../zlib-roundtrip/ (AmLang version)
 * one-for-one, but calls zlib directly with no AmLang runtime in
 * between. If this fails on AmigaOS the same way the AmLang version
 * does, the bug is in the m68k zlib library itself and not in our
 * AmLang↔C bridge. If it passes here but fails in the AmLang version,
 * the bridge is at fault.
 *
 * Output format matches the AmLang version so the two reports can be
 * diff'd line-for-line.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

/* ----------------- payload builders ---------------------------------- */

/* Build a buffer that resembles a tiny git tree object's wrapped form
 * ("tree <n>\0" + entries). We don't need a real tree — we just want
 * the embedded NUL and high-bit raw-SHA bytes that real trees carry,
 * since those are exactly the shape that exposed past Amiga zlib bugs.
 * Mirrors makeTreeShapedPayload in the AmLang example. */
static unsigned char *make_tree_shaped(int entries, size_t *out_len)
{
    size_t body_cap = entries * 64;
    unsigned char *body = malloc(body_cap);
    size_t bl = 0;

    for (int i = 0; i < entries; i++) {
        char header[64];
        int hn = snprintf(header, sizeof(header), "100644 file%d.txt", i);
        memcpy(body + bl, header, hn); bl += hn;
        body[bl++] = 0;
        for (int k = 0; k < 20; k++) {
            body[bl++] = (unsigned char)((i * 20 + k) % 256);
        }
    }

    char prefix[64];
    int pn = snprintf(prefix, sizeof(prefix), "tree %zu", bl);
    size_t total = pn + 1 + bl;
    unsigned char *out = malloc(total);
    memcpy(out, prefix, pn);
    out[pn] = 0;
    memcpy(out + pn + 1, body, bl);
    free(body);

    *out_len = total;
    return out;
}

/* Repeats "the quick brown fox jumps over the lazy dog. " until we
 * have at least `target` bytes. Compresses well — similar to real
 * commit messages / source. */
static unsigned char *make_redundant(size_t target, size_t *out_len)
{
    static const char snippet[] = "the quick brown fox jumps over the lazy dog. ";
    size_t s = sizeof(snippet) - 1;
    size_t total = ((target + s - 1) / s) * s;
    unsigned char *out = malloc(total);
    for (size_t i = 0; i < total; i++) {
        out[i] = (unsigned char)snippet[i % s];
    }
    *out_len = total;
    return out;
}

/* 256 distinct byte values — every UByte covered. */
static unsigned char *make_all_bytes(size_t *out_len)
{
    unsigned char *out = malloc(256);
    for (int i = 0; i < 256; i++) {
        out[i] = (unsigned char)i;
    }
    *out_len = 256;
    return out;
}

/* ----------------- the round-trip itself ----------------------------- */

static void dump_head(const char *prefix,
                      const unsigned char *bytes, size_t len, size_t max)
{
    printf("%s", prefix);
    size_t n = len < max ? len : max;
    for (size_t i = 0; i < n; i++) {
        printf(" %u", (unsigned)bytes[i]);
    }
    putchar('\n');
}

/* Return 1 on failure, 0 on success. */
static int run_case(const char *label, unsigned char *orig, size_t orig_len)
{
    printf("--- %s (%zu bytes) ---\n", label, orig_len);

    /* Match the AmLang Zlib.deflate sizing: oversize the dest buffer
     * well beyond compressBound, since the comment in Zlib.c notes
     * compressBound() under-promises on AmigaOS. */
    size_t safe = orig_len * 2 + 1024;
    uLong bound = compressBound((uLong)orig_len);
    if ((size_t)bound > safe) safe = (size_t)bound;

    unsigned char *compressed = malloc(safe);

    /* Force Z_FIXED strategy: m68k zlib's stored- and dynamic-Huffman
     * paths produce corrupt block headers (see the AmLang version's
     * head-byte diff). Fixed Huffman is the only path that
     * round-trips. */
    z_stream dstrm;
    memset(&dstrm, 0, sizeof(dstrm));
    dstrm.next_in = orig;
    dstrm.avail_in = (uInt)orig_len;
    dstrm.next_out = compressed;
    dstrm.avail_out = (uInt)safe;
    int rc = deflateInit2(&dstrm, Z_DEFAULT_COMPRESSION, Z_DEFLATED,
                          15, 8, Z_FIXED);
    if (rc != Z_OK) {
        printf("  FAIL: deflateInit2 returned %d\n", rc);
        free(compressed);
        return 1;
    }
    rc = deflate(&dstrm, Z_FINISH);
    if (rc != Z_STREAM_END) {
        printf("  FAIL: deflate() returned %d\n", rc);
        deflateEnd(&dstrm);
        free(compressed);
        return 1;
    }
    uLong clen = dstrm.total_out;
    deflateEnd(&dstrm);
    printf("  deflated to %lu bytes\n", (unsigned long)clen);
    dump_head("  head:", compressed, (size_t)clen, 16);

    /* Sized inflate — we know the expected uncompressed length so we
     * can pre-size the dest. If this fails but unsized works, the
     * sized API is buggy. If both fail, the bytes are bad. */
    unsigned char *restored = malloc(orig_len > 0 ? orig_len : 1);
    uLongf rlen = (uLongf)orig_len;
    rc = uncompress(restored, &rlen, compressed, clen);
    int sized_ok = (rc == Z_OK && rlen == orig_len &&
                    memcmp(restored, orig, orig_len) == 0);
    if (sized_ok) {
        printf("  sized inflate: OK\n");
    } else {
        printf("  sized inflate: FAIL (rc=%d, len=%lu)\n",
               rc, (unsigned long)rlen);
    }
    free(restored);

    /* Unsized streaming inflate — same shape as Zlib.inflateUnsized
     * in am-z. Grow-by-doubling output buffer, single zlib stream. */
    size_t cap = 4096;
    size_t outlen = 0;
    unsigned char *buf = malloc(cap);

    z_stream strm;
    memset(&strm, 0, sizeof(strm));
    strm.next_in = compressed;
    strm.avail_in = (uInt)clen;
    rc = inflateInit(&strm);
    if (rc != Z_OK) {
        printf("  FAIL: inflateInit returned %d\n", rc);
        free(buf); free(compressed);
        return 1;
    }
    int done = 0, fail = 0;
    while (!done) {
        strm.next_out = buf + outlen;
        strm.avail_out = (uInt)(cap - outlen);
        rc = inflate(&strm, Z_NO_FLUSH);
        outlen = cap - strm.avail_out;
        if (rc == Z_STREAM_END) {
            done = 1;
        } else if (rc == Z_OK || rc == Z_BUF_ERROR) {
            size_t new_cap = cap * 2;
            unsigned char *nb = realloc(buf, new_cap);
            if (!nb) { fail = 1; break; }
            buf = nb; cap = new_cap;
        } else {
            printf("  FAIL: inflate returned %d (Z_DATA_ERROR=%d)\n",
                   rc, Z_DATA_ERROR);
            fail = 1;
            break;
        }
    }
    inflateEnd(&strm);
    printf("  unsized inflate: %zu bytes; consumed=%lu\n", outlen,
           (unsigned long)strm.total_in);

    int ok = !fail && outlen == orig_len &&
             memcmp(buf, orig, orig_len) == 0;
    free(buf);
    free(compressed);

    if (ok) {
        printf("  OK\n");
        return 0;
    }
    printf("  FAIL\n");
    return 1;
}

/* ----------------- driver -------------------------------------------- */

int main(void)
{
    /* Smoke test: does the zlib header we're compiling against match
     * the runtime library we're linking? A mismatch in z_stream's
     * field layout (different ZLIB_VERSION at header-time vs link-time)
     * makes deflate write next_out at the wrong offset and explains
     * the "header + trailer correct but payload all zeros" we're
     * seeing on m68k. */
    printf("zlib header version:  %s\n", ZLIB_VERSION);
    printf("zlib runtime version: %s\n", zlibVersion());
    printf("sizeof(z_stream):     %zu\n", sizeof(z_stream));
    printf("\n");

    int failures = 0;

    /* Case 1: tiny ASCII. */
    {
        unsigned char *p = (unsigned char *)"hello";
        failures += run_case("tiny ASCII", p, 5);
    }

    /* Case 2-3: git tree-shaped. */
    {
        size_t n;
        unsigned char *p = make_tree_shaped(1, &n);
        failures += run_case("git tree-shaped (one entry)", p, n);
        free(p);
    }
    {
        size_t n;
        unsigned char *p = make_tree_shaped(8, &n);
        failures += run_case("git tree-shaped (8 entries)", p, n);
        free(p);
    }

    /* Case 4: redundant 2 KB — forces a real deflate stream. */
    {
        size_t n;
        unsigned char *p = make_redundant(2048, &n);
        failures += run_case("redundant 2 KB", p, n);
        free(p);
    }

    /* Case 5: single NUL — minimal-size edge case. */
    {
        unsigned char zero = 0;
        failures += run_case("single NUL", &zero, 1);
    }

    /* Case 6: every byte 0..255 — exercises the full byte range. */
    {
        size_t n;
        unsigned char *p = make_all_bytes(&n);
        failures += run_case("every byte 0..255", p, n);
        free(p);
    }

    printf("\n");
    if (failures == 0) {
        printf("ALL ROUND-TRIPS PASSED\n");
        return 0;
    }
    printf("FAILURES: %d\n", failures);
    return 1;
}
