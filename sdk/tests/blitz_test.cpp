// RUN: c++ -std=c++17 -Wall -Isdk/include -Ios/components/cpos_core sdk/tests/blitz_test.cpp -o $OUT && $OUT
// Host test of the Blitz link pieces (os/components/cpos_core/blitz_core.h).
#include "blitz_core.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static void hexs(const uint8_t *p, size_t n, char *o) { bl_hex(p, n, o); }

int main() {
    char hx[100];
    uint8_t d[32];
    // SHA-256 known answers
    bl_sha256("abc", 3, d); hexs(d, 32, hx);
    CHECK(!strcmp(hx, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    bl_sha256("", 0, d); hexs(d, 32, hx);
    CHECK(!strcmp(hx, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    const char *two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    bl_sha256(two, strlen(two), d); hexs(d, 32, hx);
    CHECK(!strcmp(hx, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));

    // HMAC-SHA256, RFC 4231 case 1 and 2
    uint8_t k1[20]; memset(k1, 0x0b, 20);
    bl_hmac(k1, 20, "Hi There", 8, d); hexs(d, 32, hx);
    CHECK(!strcmp(hx, "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7"));
    bl_hmac((const uint8_t *)"Jefe", 4, "what do ya want for nothing?", 28, d); hexs(d, 32, hx);
    CHECK(!strcmp(hx, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"));

    // base64 RFC 4648
    char b[64];
    CHECK(bl_b64_enc((const uint8_t *)"foobar", 6, b, sizeof b) == 8 && !strcmp(b, "Zm9vYmFy"));
    CHECK(bl_b64_enc((const uint8_t *)"fo", 2, b, sizeof b) == 4 && !strcmp(b, "Zm8="));
    CHECK(bl_b64_enc((const uint8_t *)"f", 1, b, sizeof b) == 4 && !strcmp(b, "Zg=="));
    uint8_t o[16];
    CHECK(bl_b64_dec("Zm9vYg==", o, sizeof o) == 4 && !memcmp(o, "foob", 4));
    CHECK(bl_b64_dec("Zm9vYg", o, sizeof o) == 4);            // no padding
    CHECK(bl_b64_dec("-_-_", o, sizeof o) == 3 && o[0] == 0xfb); // url-safe alphabet
    CHECK(bl_b64_dec("Zm9v!", o, sizeof o) == -1);
    CHECK(bl_b64_enc((const uint8_t *)"foobar", 6, b, 8) == -1);  // does not fit

    // device id
    uint8_t key[32];
    for (int i = 0; i < 32; i++) key[i] = (uint8_t)i;
    char id[20];
    bl_device_id(key, id);
    CHECK(strlen(id) == 19 && !strncmp(id, "hg-", 3));
    bl_sha256(key, 32, d); hexs(d, 32, hx);
    CHECK(!strncmp(id + 3, hx, 16));

    // mac = base64(hmac(key, prefix|id|nonce)) with the nonce text as sent
    char mac[64], expect_msg[160];
    snprintf(expect_msg, sizeof expect_msg, "hermes-gadget/v1|%s|%s", id, "AAECAwQFBgcICQoLDA0ODw==");
    bl_hmac(key, 32, expect_msg, strlen(expect_msg), d);
    bl_b64_enc(d, 32, b, sizeof b);
    CHECK(bl_mac(key, id, "AAECAwQFBgcICQoLDA0ODw==", mac, sizeof mac) == 44 && !strcmp(mac, b));

    // known answers published by the Hermes Gadget repo (tests/test_protocol.py): key = bytes(range(32))
    CHECK(!strcmp(id, "hg-630dcd2966c43366"));
    CHECK(bl_mac(key, id, "bm9uY2Utbm9uY2Utbm9uY2U=", mac, sizeof mac) == 44 && !strcmp(mac, "AMUEF53Phk8+1vHw7R8PgiDwlPd8rXUx+cgyYv1YJX0="));

    // JSON reader
    char v[64];
    const char *w = "{\"type\":\"welcome\",\"session\":\"s1\",\"paired\":false,\"heartbeat_s\":20,\"x\":{\"text\":\"inner\"},\"text\":\"a\\n\\\"b\\\" \\u00e9\"}";
    CHECK(bl_json_get(w, "type", v, sizeof v) && !strcmp(v, "welcome"));
    CHECK(bl_json_get(w, "paired", v, sizeof v) && !strcmp(v, "false"));
    CHECK(bl_json_get(w, "heartbeat_s", v, sizeof v) && !strcmp(v, "20"));
    CHECK(bl_json_get(w, "text", v, sizeof v) && !strcmp(v, "a\n\"b\" ?"));   // top-level, not the nested one
    CHECK(!bl_json_get(w, "nope", v, sizeof v));
    CHECK(!bl_json_get(w, "x", v, sizeof v));                                  // objects are not scalars
    CHECK(bl_json_get("{ \"type\" : \"ping\" , \"ts\" : 1727950000000 }", "ts", v, sizeof v) && !strcmp(v, "1727950000000"));
    CHECK(bl_json_get(w, "text", v, 4) && !strcmp(v, "a\n\""));                // truncates safely

    // JSON writer
    char esc[64];
    CHECK(bl_json_esc("a\"b\\c\n", esc, sizeof esc) == 9 && !strcmp(esc, "a\\\"b\\\\c\\n"));
    CHECK(bl_json_esc("abcdef", esc, 4) == -1);
    char m[256];
    int n = bl_msg_text(m, sizeof m, 3, "hola \"Blitz\"");
    CHECK(n > 0 && !strcmp(m, "{\"type\":\"text\",\"id\":\"t3\",\"text\":\"hola \\\"Blitz\\\"\"}"));
    CHECK(bl_json_get(m, "text", v, sizeof v) && !strcmp(v, "hola \"Blitz\""));    // round trip
    CHECK(bl_msg_text(m, 20, 1, "this will not fit at all") == -1);
    n = bl_msg_hello(m, sizeof m, id, "Cardputer", "cardputer-adv", "0.14.2", "", 240, 135, 34, 8);
    CHECK(n > 0 && bl_json_get(m, "type", v, sizeof v) && !strcmp(v, "hello") && !strstr(m, "token"));
    n = bl_msg_hello(m, sizeof m, id, "Cardputer", "cardputer-adv", "0.14.2", "se\"cret", 240, 135, 34, 8);
    CHECK(n > 0 && strstr(m, "\"token\":\"se\\\"cret\""));
    CHECK(bl_msg_auth_key(m, sizeof m, key) > 0 && bl_json_get(m, "key", v, sizeof v) && bl_b64_dec(v, o, 3) == -1);
    uint8_t back[40];
    CHECK(bl_b64_dec(v, back, sizeof back) == 32 && !memcmp(back, key, 32));
    CHECK(bl_msg_auth_mac(m, sizeof m, key, id, "AAEC") > 0 && bl_json_get(m, "mac", v, sizeof v) && strlen(v) == 44);
    CHECK(bl_msg_pong(m, sizeof m, "1727950000000") > 0 && !strcmp(m, "{\"type\":\"pong\",\"ts\":1727950000000}"));

    // WebSocket frames: small, 16-bit and 64-bit lengths
    uint8_t mask[4] = {1, 2, 3, 4}, fr[300];
    size_t fl = bl_ws_frame(fr, BL_OP_TEXT, (const uint8_t *)"hi", 2, mask);
    CHECK(fl == 8 && fr[0] == 0x81 && fr[1] == 0x82 && (fr[6] ^ mask[0]) == 'h' && (fr[7] ^ mask[1]) == 'i');
    bl_ws_hdr h;
    CHECK(bl_ws_parse(fr, 1, &h) == 0);
    CHECK(bl_ws_parse(fr, fl, &h) == 1 && h.fin && h.opcode == BL_OP_TEXT && h.masked && h.hdr == 6 && h.len == 2);
    uint8_t big[200];
    memset(big, 'x', sizeof big);
    fl = bl_ws_frame(fr, BL_OP_TEXT, big, 200, mask);
    CHECK(fl == 200 + 8 && fr[1] == (0x80 | 126) && bl_ws_parse(fr, fl, &h) == 1 && h.len == 200 && h.hdr == 8);
    uint8_t srv[4] = {0x81, 126, 0x04, 0x00};  // unmasked server frame of 1024 bytes
    CHECK(bl_ws_parse(srv, 4, &h) == 1 && !h.masked && h.len == 1024 && h.hdr == 4);
    uint8_t s64[10] = {0x82, 127, 0, 0, 0, 0, 0, 1, 0, 0};
    CHECK(bl_ws_parse(s64, 10, &h) == 1 && h.len == 65536 && h.hdr == 10);
    CHECK(bl_ws_parse(s64, 9, &h) == 0);
    uint8_t ping[2] = {0x89, 0};
    CHECK(bl_ws_parse(ping, 2, &h) == 1 && h.opcode == BL_OP_PING && h.len == 0);

    printf("%s\n", fails ? "FAILED" : "ok");
    return fails ? 1 : 0;
}
