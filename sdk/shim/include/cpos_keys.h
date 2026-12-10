// cpos_keys.h - marco unico de teclas de CardputerOS (header-only, sin dependencias del OS).
//
//   ;  arriba / anterior        ,  izquierda / menos / pestana anterior
//   .  abajo  / siguiente       /  derecha   / mas   / pestana siguiente
//   Enter  elegir / confirmar   `  (Esc) volver un nivel / cancelar
//   Tab    siguiente seccion    Space  accion secundaria (pausa, on/off)
//   Del    borrar texto o borrar el elemento elegido. NUNCA es "volver".
//   Fn+`   salir de la app: lo maneja el OS, aqui siempre da NONE.
//
// Modos: MENU (estricto), GAME (suma WASD, solo juegos y mandos) y TEXT (pantallas con entrada de
// texto: las flechas son Fn+; . , / porque sin Fn esas teclas escriben el caracter).
// Valido con cualquier struct tipo Keyboard_Class::KeysState (word, enter, del, tab, space, fn).
#pragma once
#include <string.h>

namespace keys {

enum Nav : unsigned char { NONE = 0, UP, DOWN, LEFT, RIGHT, OK, BACK, NEXT, ACT };
enum Mode : unsigned char { MENU = 0, GAME = 1, TEXT = 2 };

template <class KS> inline bool has(const KS &ks, const char *chars) {
    for (char c : ks.word)
        if (c && strchr(chars, c)) return true;
    return false;
}

// Primera accion estandar de este estado de teclado (orden fijo: OK, BACK, flechas, NEXT, ACT).
template <class KS> inline Nav nav(const KS &ks, Mode mode = MENU) {
    if (has(ks, "`")) return ks.fn ? NONE : BACK;  // Fn+` = salir (OS); ` solo = Esc
    if (ks.enter) return OK;
    bool text = mode == TEXT;
    if (!text || ks.fn) {  // en texto, las flechas exigen Fn
        bool g = mode == GAME;
        if (has(ks, g ? ";wW" : ";")) return UP;
        if (has(ks, g ? ".sS" : ".")) return DOWN;
        if (has(ks, g ? ",aA" : ",")) return LEFT;
        if (has(ks, g ? "/dD" : "/")) return RIGHT;
    }
    if (ks.tab) return NEXT;
    if (ks.space && !text) return ACT;  // en texto, el espacio escribe
    return NONE;
}

template <class KS> inline bool isBack(const KS &ks) { return nav(ks, MENU) == BACK; }
template <class KS> inline bool isErase(const KS &ks) { return ks.del; }  // Del: borrar, nunca volver

// Mueve un cursor de lista con wrap uniforme (abajo del ultimo => primero). Devuelve true si se movio.
inline bool moveCursor(Nav n, int &sel, int count) {
    if (count <= 0 || (n != UP && n != DOWN)) return false;
    sel = n == DOWN ? (sel + 1) % count : (sel + count - 1) % count;
    return true;
}

}  // namespace keys
