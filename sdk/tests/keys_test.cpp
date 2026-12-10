// RUN: c++ -std=c++17 -Wall -Isdk/shim/include sdk/tests/keys_test.cpp -o $OUT && $OUT
// Host test del marco unico de teclas (sdk/shim/include/cpos_keys.h).
#include "cpos_keys.h"
#include <stdio.h>
#include <vector>

struct KS {
    bool tab = false, fn = false, del = false, enter = false, space = false;
    std::vector<char> word;
};
static KS K(const char *chars, bool fn = false) {
    KS k;
    k.fn = fn;
    for (; *chars; chars++) k.word.push_back(*chars);
    return k;
}

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main() {
    using namespace keys;
    // menu estricto
    CHECK(nav(K(";")) == UP);
    CHECK(nav(K(".")) == DOWN);
    CHECK(nav(K(",")) == LEFT);
    CHECK(nav(K("/")) == RIGHT);
    CHECK(nav(K("`")) == BACK);
    CHECK(nav(K("w")) == NONE && nav(K("s")) == NONE && nav(K("a")) == NONE && nav(K("d")) == NONE);
    KS e; e.enter = true; CHECK(nav(e) == OK);
    // Del nunca es volver
    KS d; d.del = true; CHECK(nav(d) == NONE); CHECK(isErase(d)); CHECK(!isBack(d));
    KS t; t.tab = true; CHECK(nav(t) == NEXT);
    KS sp; sp.space = true; CHECK(nav(sp) == ACT);
    // Fn+` lo maneja el OS
    CHECK(nav(K("`", true)) == NONE);
    CHECK(!isBack(K("`", true)));
    CHECK(isBack(K("`")));
    // juegos y mandos: suma WASD
    CHECK(nav(K("w"), GAME) == UP && nav(K("s"), GAME) == DOWN);
    CHECK(nav(K("a"), GAME) == LEFT && nav(K("D"), GAME) == RIGHT);
    CHECK(nav(K(";"), GAME) == UP && nav(K("/"), GAME) == RIGHT);
    // texto: sin Fn escribe, con Fn son flechas; Esc cancela; espacio escribe
    CHECK(nav(K(";"), TEXT) == NONE && nav(K("/"), TEXT) == NONE);
    CHECK(nav(K(";", true), TEXT) == UP && nav(K(",", true), TEXT) == LEFT);
    CHECK(nav(K("`"), TEXT) == BACK);
    KS sp2; sp2.space = true; CHECK(nav(sp2, TEXT) == NONE);
    // cursor con wrap
    int sel = 0;
    CHECK(moveCursor(UP, sel, 3) && sel == 2);
    CHECK(moveCursor(DOWN, sel, 3) && sel == 0);
    CHECK(!moveCursor(LEFT, sel, 3) && !moveCursor(DOWN, sel, 0));
    CHECK(has(K("xyz"), "z") && !has(K("xyz"), "q"));
    if (fails) { printf("%d FAIL\n", fails); return 1; }
    printf("PASS keys_test\n");
    return 0;
}
