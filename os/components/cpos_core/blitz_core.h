/* blitz_core.h - pure pieces of the link between the PET (Blitz) and a Hermes Agent running the community
   "Hermes Gadget" plugin: SHA-256, HMAC, base64, a tiny JSON reader/writer, the protocol messages and the
   WebSocket framing. No OS calls: host test in sdk/tests/blitz_test.cpp.
   Protocol: github.com/Adolanium/hermes-gadget-sdk (docs/protocol.md, version 1), text only. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* ---- SHA-256 and HMAC ------------------------------------------------------------------------ */
typedef struct { uint32_t h[8]; uint8_t buf[64]; uint64_t len; uint32_t n; } bl_sha;

static inline uint32_t bl_ror(uint32_t x, int r) { return (x >> r) | (x << (32 - r)); }

static inline void bl_sha_block(bl_sha *s, const uint8_t *p) {
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
        0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
        0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
        0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
        0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
        0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t w[64], a, b, c, d, e, f, g, h;
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = bl_ror(w[i - 15], 7) ^ bl_ror(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = bl_ror(w[i - 2], 17) ^ bl_ror(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    a = s->h[0]; b = s->h[1]; c = s->h[2]; d = s->h[3]; e = s->h[4]; f = s->h[5]; g = s->h[6]; h = s->h[7];
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = h + (bl_ror(e, 6) ^ bl_ror(e, 11) ^ bl_ror(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
        uint32_t t2 = (bl_ror(a, 2) ^ bl_ror(a, 13) ^ bl_ror(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    s->h[0] += a; s->h[1] += b; s->h[2] += c; s->h[3] += d; s->h[4] += e; s->h[5] += f; s->h[6] += g; s->h[7] += h;
}

static inline void bl_sha_init(bl_sha *s) {
    static const uint32_t i0[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    memcpy(s->h, i0, sizeof i0);
    s->len = 0;
    s->n = 0;
}

static inline void bl_sha_update(bl_sha *s, const void *data, size_t n) {
    const uint8_t *p = (const uint8_t *)data;
    s->len += n;
    while (n) {
        uint32_t k = 64 - s->n;
        if (k > n) k = (uint32_t)n;
        memcpy(s->buf + s->n, p, k);
        s->n += k; p += k; n -= k;
        if (s->n == 64) { bl_sha_block(s, s->buf); s->n = 0; }
    }
}

static inline void bl_sha_final(bl_sha *s, uint8_t out[32]) {
    uint64_t bits = s->len * 8;
    uint8_t pad = 0x80;
    bl_sha_update(s, &pad, 1);
    pad = 0;
    while (s->n != 56) bl_sha_update(s, &pad, 1);
    uint8_t lb[8];
    for (int i = 0; i < 8; i++) lb[i] = (uint8_t)(bits >> (56 - 8 * i));
    bl_sha_update(s, lb, 8);
    for (int i = 0; i < 8; i++) { out[i * 4] = (uint8_t)(s->h[i] >> 24); out[i * 4 + 1] = (uint8_t)(s->h[i] >> 16); out[i * 4 + 2] = (uint8_t)(s->h[i] >> 8); out[i * 4 + 3] = (uint8_t)s->h[i]; }
}

static inline void bl_sha256(const void *data, size_t n, uint8_t out[32]) {
    bl_sha s;
    bl_sha_init(&s);
    bl_sha_update(&s, data, n);
    bl_sha_final(&s, out);
}

static inline void bl_hmac(const uint8_t *key, size_t kn, const void *msg, size_t mn, uint8_t out[32]) {
    uint8_t k[64] = {0}, ip[64], op[64], in[32];
    if (kn > 64) bl_sha256(key, kn, k); else memcpy(k, key, kn);
    for (int i = 0; i < 64; i++) { ip[i] = k[i] ^ 0x36; op[i] = k[i] ^ 0x5c; }
    bl_sha s;
    bl_sha_init(&s); bl_sha_update(&s, ip, 64); bl_sha_update(&s, msg, mn); bl_sha_final(&s, in);
    bl_sha_init(&s); bl_sha_update(&s, op, 64); bl_sha_update(&s, in, 32); bl_sha_final(&s, out);
}

/* ---- base64 (standard alphabet, '=' padding) --------------------------------------------------- */
static inline int bl_b64_enc(const uint8_t *in, size_t n, char *out, size_t max) {
    static const char A[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t need = (n + 2) / 3 * 4;
    if (max < need + 1) return -1;
    size_t o = 0;
    for (size_t i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)in[i] << 16 | (i + 1 < n ? (uint32_t)in[i + 1] << 8 : 0) | (i + 2 < n ? in[i + 2] : 0);
        out[o++] = A[v >> 18 & 63]; out[o++] = A[v >> 12 & 63];
        out[o++] = i + 1 < n ? A[v >> 6 & 63] : '=';
        out[o++] = i + 2 < n ? A[v & 63] : '=';
    }
    out[o] = 0;
    return (int)o;
}

static inline int bl_b64_val(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+' || c == '-') return 62;
    if (c == '/' || c == '_') return 63;
    return -1;
}

/* accepts the standard and the URL-safe alphabet, with or without padding; returns the byte count or -1 */
static inline int bl_b64_dec(const char *in, uint8_t *out, size_t max) {
    uint32_t acc = 0;
    int bits = 0;
    size_t o = 0;
    for (; *in && *in != '='; in++) {
        int v = bl_b64_val(*in);
        if (v < 0) return -1;
        acc = acc << 6 | (uint32_t)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            if (o >= max) return -1;
            out[o++] = (uint8_t)(acc >> bits);
        }
    }
    return (int)o;
}

static inline void bl_hex(const uint8_t *in, size_t n, char *out) {
    static const char H[] = "0123456789abcdef";
    for (size_t i = 0; i < n; i++) { out[i * 2] = H[in[i] >> 4]; out[i * 2 + 1] = H[in[i] & 15]; }
    out[n * 2] = 0;
}

/* ---- tiny JSON: top-level string/number/bool lookup, and string escaping ---------------------- */
/* Copies the value of top-level member `key` of the object `j` into out (strings unescaped, other
   scalars as their text). Returns 1 if found. Nested objects and arrays are skipped, so a "text"
   inside a nested object never matches. Non-ASCII \u escapes become '?'. */
static inline int bl_json_get(const char *j, const char *key, char *out, size_t max) {
    size_t kl = strlen(key);
    int depth = 0;
    const char *p = j;
    if (max) out[0] = 0;
    for (; *p; p++) {
        char c = *p;
        if (c == '{' || c == '[') { depth++; continue; }
        if (c == '}' || c == ']') { depth--; continue; }
        if (c != '"') continue;
        const char *s = ++p;
        while (*p && *p != '"') { if (*p == '\\' && p[1]) p++; p++; }
        if (!*p) return 0;
        const char *e = p;  /* the closing quote */
        const char *q = e + 1;
        while (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r') q++;
        if (*q != ':' || depth != 1 || (size_t)(e - s) != kl || strncmp(s, key, kl) != 0) continue;
        q++;
        while (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r') q++;
        size_t o = 0;
        if (*q == '"') {
            for (q++; *q && *q != '"'; q++) {
                char ch = *q;
                if (ch == '\\' && q[1]) {
                    q++;
                    switch (*q) {
                        case 'n': ch = '\n'; break;
                        case 't': ch = '\t'; break;
                        case 'r': ch = '\r'; break;
                        case 'b': case 'f': ch = ' '; break;
                        case 'u': {
                            unsigned v = 0;
                            for (int i = 1; i <= 4 && q[i]; i++) v = v << 4 | (unsigned)(q[i] <= '9' ? q[i] - '0' : (q[i] | 32) - 'a' + 10);
                            ch = v >= 32 && v < 127 ? (char)v : '?';
                            q += 4;
                            break;
                        }
                        default: ch = *q;
                    }
                }
                if (o + 1 < max) out[o++] = ch;
            }
        } else if (*q == '{' || *q == '[') {
            return 0;
        } else {
            while (*q && *q != ',' && *q != '}' && *q != ' ' && *q != '\n') { if (o + 1 < max) out[o++] = *q; q++; }
        }
        if (max) out[o] = 0;
        return 1;
    }
    return 0;
}

/* JSON string body for s (no surrounding quotes); returns the length written or -1 when it does not fit */
static inline int bl_json_esc(const char *s, char *out, size_t max) {
    size_t o = 0;
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        const char *rep = NULL;
        char u[8];
        if (c == '"') rep = "\\\"";
        else if (c == '\\') rep = "\\\\";
        else if (c == '\n') rep = "\\n";
        else if (c == '\r') rep = "\\r";
        else if (c == '\t') rep = "\\t";
        else if (c < 32) { snprintf(u, sizeof u, "\\u%04x", c); rep = u; }
        if (rep) {
            size_t l = strlen(rep);
            if (o + l + 1 > max) return -1;
            memcpy(out + o, rep, l); o += l;
        } else {
            if (o + 2 > max) return -1;
            out[o++] = (char)c;
        }
    }
    if (o + 1 > max) return -1;
    out[o] = 0;
    return (int)o;
}

/* ---- Hermes Gadget protocol v1 (text only) ------------------------------------------------------ */
#define BL_PROTO_PREFIX "hermes-gadget/v1|"

/* device_id = "hg-" + the first 16 hex characters of sha256(key) */
static inline void bl_device_id(const uint8_t key[32], char out[20]) {
    uint8_t h[32];
    char hex[65];
    bl_sha256(key, 32, h);
    bl_hex(h, 32, hex);
    memcpy(out, "hg-", 3);
    memcpy(out + 3, hex, 16);
    out[19] = 0;
}

/* mac = base64( HMAC-SHA256(key, "hermes-gadget/v1|" + device_id + "|" + nonce) ); nonce is the text
   exactly as the server sent it in `challenge`. */
static inline int bl_mac(const uint8_t key[32], const char *device_id, const char *nonce, char *out, size_t max) {
    char msg[160];
    int n = snprintf(msg, sizeof msg, BL_PROTO_PREFIX "%s|%s", device_id, nonce);
    if (n <= 0 || n >= (int)sizeof msg) return -1;
    uint8_t m[32];
    bl_hmac(key, 32, msg, (size_t)n, m);
    return bl_b64_enc(m, 32, out, max);
}

static inline int bl_msg_auth_key(char *out, size_t max, const uint8_t key[32]) {
    char b[48];
    if (bl_b64_enc(key, 32, b, sizeof b) < 0) return -1;
    return snprintf(out, max, "{\"type\":\"auth\",\"key\":\"%s\"}", b);
}

static inline int bl_msg_auth_mac(char *out, size_t max, const uint8_t key[32], const char *device_id, const char *nonce) {
    char b[48];
    if (bl_mac(key, device_id, nonce, b, sizeof b) < 0) return -1;
    return snprintf(out, max, "{\"type\":\"auth\",\"mac\":\"%s\"}", b);
}

/* hello: a text-only device with a small colour screen. token may be "" (then it is left out). */
static inline int bl_msg_hello(char *out, size_t max, const char *device_id, const char *name, const char *board,
                               const char *fw, const char *token, int w, int h, int cols, int rows) {
    char tok[96] = "";
    if (token && *token) {
        char t[64];
        if (bl_json_esc(token, t, sizeof t) < 0) return -1;
        snprintf(tok, sizeof tok, ",\"token\":\"%s\"", t);
    }
    int n = snprintf(out, max,
                     "{\"type\":\"hello\",\"proto\":1,\"device_id\":\"%s\",\"name\":\"%s\",\"board\":\"%s\",\"firmware\":\"%s\"%s,"
                     "\"caps\":{\"display\":{\"width\":%d,\"height\":%d,\"color\":true,\"charset\":\"ascii\",\"text_cols\":%d,\"text_rows\":%d}}}",
                     device_id, name, board, fw, tok, w, h, cols, rows);
    return n > 0 && (size_t)n < max ? n : -1;
}

static inline int bl_msg_text(char *out, size_t max, int id, const char *text) {
    int n = snprintf(out, max, "{\"type\":\"text\",\"id\":\"t%d\",\"text\":\"", id);
    if (n < 0 || (size_t)n >= max) return -1;
    int e = bl_json_esc(text, out + n, max - (size_t)n);
    if (e < 0 || (size_t)(n + e + 3) > max) return -1;
    memcpy(out + n + e, "\"}", 3);
    return n + e + 2;
}

static inline int bl_msg_pong(char *out, size_t max, const char *ts) {
    int n = snprintf(out, max, "{\"type\":\"pong\",\"ts\":%s}", ts && *ts ? ts : "0");
    return n > 0 && (size_t)n < max ? n : -1;
}

/* ---- WebSocket framing (RFC 6455) ------------------------------------------------------------ */
enum { BL_OP_CONT = 0, BL_OP_TEXT = 1, BL_OP_BIN = 2, BL_OP_CLOSE = 8, BL_OP_PING = 9, BL_OP_PONG = 10 };

/* Client frame: FIN set, masked. out needs n + 14 bytes. Returns the frame length. */
static inline size_t bl_ws_frame(uint8_t *out, int opcode, const uint8_t *p, size_t n, const uint8_t mask[4]) {
    size_t o = 0;
    out[o++] = (uint8_t)(0x80 | opcode);
    if (n < 126) out[o++] = (uint8_t)(0x80 | n);
    else if (n < 65536) { out[o++] = 0x80 | 126; out[o++] = (uint8_t)(n >> 8); out[o++] = (uint8_t)n; }
    else { out[o++] = 0x80 | 127; for (int i = 7; i >= 0; i--) out[o++] = (uint8_t)((uint64_t)n >> (8 * i)); }
    memcpy(out + o, mask, 4);
    o += 4;
    for (size_t i = 0; i < n; i++) out[o + i] = p[i] ^ mask[i & 3];
    return o + n;
}

typedef struct { int fin, opcode, masked; size_t hdr, len; uint8_t mask[4]; } bl_ws_hdr;

/* Reads a frame header from n buffered bytes. 1 = parsed (hdr bytes consumed), 0 = need more bytes. */
static inline int bl_ws_parse(const uint8_t *b, size_t n, bl_ws_hdr *h) {
    if (n < 2) return 0;
    h->fin = b[0] >> 7;
    h->opcode = b[0] & 15;
    h->masked = b[1] >> 7;
    uint64_t len = b[1] & 127;
    size_t o = 2;
    if (len == 126) { if (n < 4) return 0; len = (uint64_t)b[2] << 8 | b[3]; o = 4; }
    else if (len == 127) {
        if (n < 10) return 0;
        len = 0;
        for (int i = 0; i < 8; i++) len = len << 8 | b[2 + i];
        o = 10;
    }
    if (h->masked) { if (n < o + 4) return 0; memcpy(h->mask, b + o, 4); o += 4; }
    h->hdr = o;
    h->len = (size_t)len;
    return 1;
}
