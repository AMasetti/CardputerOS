/*
 * Talk to Blitz: a chat with the Hermes Agent over the Hermes Gadget plugin (see blitz.c).
 * Enter writes a message, ; . scroll, c cancels the answer being written, s sets the server, Esc leaves.
 */
#include "ui.h"
#include "blitz.h"
#include "theme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOG_MAX 8
#define TEXT_MAX 1500
#define LINES_MAX 520
#define BODY_Y 22
#define BODY_ROWS 7
#define LINE_H 12

typedef struct { char role; char *text; } msg_t; /* role: 'u' you, 'b' Blitz, 's' system */
static msg_t s_log[LOG_MAX];
static int s_n;
static int s_scroll;

typedef struct { const char *s; uint16_t len; char role; } line_t;
static line_t s_lines[LINES_MAX];

static void log_add(char role, const char *text) {
    if (s_n == LOG_MAX) { free(s_log[0].text); memmove(&s_log[0], &s_log[1], sizeof(msg_t) * (LOG_MAX - 1)); s_n--; }
    size_t l = strlen(text);
    int cut = l > TEXT_MAX;
    char *c = malloc((cut ? TEXT_MAX : l) + 4);
    if (!c) return;
    memcpy(c, text, cut ? TEXT_MAX : l);
    strcpy(c + (cut ? TEXT_MAX : l), cut ? "..." : "");
    s_log[s_n].role = role;
    s_log[s_n].text = c;
    s_n++;
    s_scroll = 0;
}

static void log_clear(void) {
    for (int i = 0; i < s_n; i++) free(s_log[i].text);
    s_n = 0;
    s_scroll = 0;
}

/* word wrap `text` into lines of at most w pixels; the first line of a message carries its prefix width */
static int wrap_into(const char *text, char role, int w, int first_indent, int n) {
    const char *p = text;
    int indent = first_indent;
    while (*p && n < LINES_MAX) {
        if (*p == '\n') { s_lines[n++] = (line_t){p, 0, role}; p++; indent = 0; continue; }
        const char *start = p, *last_sp = NULL;
        int cnt = 0;
        char tmp[96];
        while (p[cnt] && p[cnt] != '\n' && cnt < (int)sizeof tmp - 1) {
            tmp[cnt] = p[cnt];
            tmp[cnt + 1] = 0;
            if (p[cnt] == ' ') last_sp = p + cnt;
            if (gfx_text_width(ui_cv, tmp) > w - indent) {
                if (last_sp && last_sp > start) cnt = (int)(last_sp - start);
                else if (cnt > 0) cnt--; /* a word wider than the line: break it */
                break;
            }
            cnt++;
        }
        if (cnt <= 0) cnt = 1;
        s_lines[n++] = (line_t){start, (uint16_t)cnt, role};
        p = start + cnt;
        while (*p == ' ') p++;
        indent = 0;
    }
    return n;
}

static void draw(const blitz_state_t *st, const char *hint) {
    const cpos_theme_t *t = cpos_theme();
    gfx_fill(ui_cv, t->bg);
    ui_header(st->ready ? (st->paired ? "Blitz" : "Blitz  (sin aprobar)") : "Blitz  (desconectado)");
    gfx_set_font(ui_cv, CPOS_FONT_JP12);
    int n = 0;
    for (int i = 0; i < s_n; i++) n = wrap_into(s_log[i].text, s_log[i].role, 232, 0, n);
    if (st->busy && st->reply && st->reply[0]) n = wrap_into(st->reply, 'b', 232, 0, n);
    int rows = BODY_ROWS;
    int max_scroll = n > rows ? n - rows : 0;
    if (s_scroll > max_scroll) s_scroll = max_scroll;
    int first = n > rows ? n - rows - s_scroll : 0;
    gfx_set_text_datum(ui_cv, 4);
    for (int r = 0; r < rows && first + r < n; r++) {
        const line_t *l = &s_lines[first + r];
        char b[100];
        int len = l->len < (int)sizeof b - 1 ? l->len : (int)sizeof b - 1;
        memcpy(b, l->s, (size_t)len);
        b[len] = 0;
        gfx_set_text_color(ui_cv, l->role == 'u' ? t->acc : l->role == 's' ? t->dim : t->txt, 0, 0);
        gfx_draw_string(ui_cv, b, 4, BODY_Y + r * LINE_H + 6);
    }
    if (max_scroll) { /* scroll position marker */
        int th = 4 + (rows * LINE_H - 8) * (max_scroll - s_scroll) / max_scroll;
        gfx_fill_rect(ui_cv, 237, BODY_Y + th - 2, 2, 8, t->edge);
    }
    gfx_fill_rect(ui_cv, 0, 110, 240, 25, t->panel);
    gfx_set_text_datum(ui_cv, 4);
    char l1[80];
    if (st->busy) snprintf(l1, sizeof l1, "Blitz piensa... %s", st->status);
    else snprintf(l1, sizeof l1, "%s", hint);
    gfx_set_text_color(ui_cv, st->busy ? t->acc : t->dim, 0, 0);
    gfx_draw_string(ui_cv, l1, 4, 119);
    gfx_set_text_color(ui_cv, t->dim, 0, 0);
    gfx_draw_string(ui_cv, st->busy ? "c: cortar   ; . scroll   `: salir" : "enter: escribir   ; . scroll   s: servidor", 4, 130);
    ui_present();
}

static void server_settings(void) {
    char url[112], tok[64];
    blitz_config_get(url, sizeof url, tok, sizeof tok);
    if (!url[0]) snprintf(url, sizeof url, "ws://");
    if (!ui_input("Servidor Hermes", url, sizeof url, 0)) return;
    if (!ui_input("Token (vacio si no usa)", tok, sizeof tok, 1)) return;
    blitz_config_set(url, tok);
    blitz_close();
}

static int connect_now(void) {
    char url[112];
    blitz_config_get(url, sizeof url, NULL, 0);
    ui_status("Conectando con Hermes...", url);
    int r = blitz_connect();
    const blitz_state_t *st = blitz_state();
    if (r < 0) { log_add('s', st->err[0] ? st->err : "No se pudo conectar"); return r; }
    if (!st->paired && st->pair_code[0]) {
        char m[160];
        snprintf(m, sizeof m, "Aprobar en el Mac: %s", st->pair_cmd);
        log_add('s', m);
    } else if (!st->paired) {
        log_add('s', "Conectado. Falta aprobar el equipo en Hermes (hermes gadget pair).");
    } else {
        log_add('s', "Conectado con Hermes.");
    }
    return 0;
}

void blitz_screen(void) {
    log_clear();
    if (!blitz_configured()) {
        ui_message("Blitz", "Primero decime donde esta tu Hermes (ws://IP:8765/gadget).");
        server_settings();
        if (!blitz_configured()) { ui_message("Blitz", "No quedo guardada la direccion del servidor."); return; }
    }
    connect_now();
    char hint[64];
    for (;;) {
        const blitz_state_t *st = blitz_state();
        snprintf(hint, sizeof hint, "%s", st->open && st->ready ? "Listo" : "Sin conexion: enter reconecta");
        draw(st, hint);
        unsigned ev = blitz_poll(30);
        if (ev & BLITZ_EV_REPLY) { if (st->reply) log_add('b', st->reply); }
        if (ev & BLITZ_EV_CLOSED) { log_add('s', st->err[0] ? st->err : "Conexion cerrada"); }
        if ((ev & BLITZ_EV_CHANGE) && st->err[0] && !(ev & BLITZ_EV_CLOSED)) log_add('s', st->err);
        if (ev) continue;
        int k = ui_key(60);
        if (k == UI_NONE) continue;
        if (k == UI_BACK) break;
        if (k == UI_UP) s_scroll += 3;
        else if (k == UI_DOWN) s_scroll = s_scroll > 3 ? s_scroll - 3 : 0;
        else if ((k == 'c' || k == 'C') && st->busy) blitz_cancel();
        else if (k == 's' || k == 'S') { if (!st->busy) { server_settings(); connect_now(); } }
        else if (k == UI_ENTER && !st->busy) {
            if (!(st->open && st->ready) && connect_now() < 0) continue;
            char m[160] = "";
            if (!ui_input("Para Blitz", m, sizeof m, 0) || !m[0]) continue;
            if (blitz_send(m) == 0) log_add('u', m);
            else log_add('s', "No se pudo enviar");
        }
    }
    blitz_close();
    log_clear();
}
