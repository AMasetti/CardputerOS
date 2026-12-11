#pragma once
#include <stdint.h>
#include "gfx.h"

#define UI_ENTER '\n'
#define UI_DEL 8
#define UI_NONE 0
/* menu navigation keys: the arrows printed on the keycaps */
#define UI_UP ';'
#define UI_DOWN '.'
#define UI_LEFT ','
#define UI_RIGHT '/'
#define UI_BACK '`'

typedef struct { char left[48]; char right[24]; uint16_t color; } ui_item_t;

/* launcher tiles */
enum { LI_APP, LI_STORE, LI_WIFI, LI_SYSTEM, LI_NOSD };
typedef struct { int kind; char name[24]; char sub[24]; uint16_t color, sub_color; const uint8_t *icon; } launcher_item_t;
int ui_launcher(const launcher_item_t *items, int n, int sel); /* index chosen with Enter */
int ui_launcher_ex(const launcher_item_t *items, int n, int sel, int *del); /* Del on a tile: returns it with *del = 1 */
uint16_t launcher_color_for(const char *name);

extern cpos_canvas_t *ui_cv;

void cpos_ui_run(void);                 /* never returns */
int ui_key(int timeout_ms);             /* next key press (with repeat) or UI_NONE */
void ui_present(void);
void ui_header(const char *title);
void ui_status(const char *l1, const char *l2); /* centered message while working */
void ui_message(const char *title, const char *text);
int ui_confirm(const char *title, const char *text);
int ui_menu(const char *title, ui_item_t *items, int n, int sel, const char *hint);
int ui_menu_ex(const char *title, ui_item_t *items, int n, int sel, const char *hint, const char *extra, int *key);
int ui_input(const char *title, char *buf, int max, int secret); /* 1 accepted, 0 cancelled */
void ui_wait_background_net(void);
void ui_progress(const char *title, const char *l2, int pct);

/* store.c */
void store_screen(void);
const char *store_repo(void);
void store_set_repo(const char *r);
int parse_version(const char *s, int v[3]);

/* intents (intents_ui.c): System > Intents, and a helper that runs one in an app */
void intents_screen(void);
int ui_run_intent(const char *path, const char *name, const char *args, char *value, size_t vmax, uint32_t timeout_ms);
int cpos_intent_os(const char *name, const char *args, char *value, size_t vmax);

/* Appearance (theme_ui.c): System > Appearance, theme and accent colour */
void appearance_screen(void);

/* PET (pet_ui.c): System > PET, Blitz.exe, which levels up with what apps do */
void pet_screen(void);
void blitz_screen(void); /* blitz_ui.c: chat with the Hermes Agent (Hermes Gadget plugin) */

/* XIP lab (xip_ui.c): System > XIP lab */
void xip_screen(void);
