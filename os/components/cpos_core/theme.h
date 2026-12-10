#pragma once
#include "theme_core.h"

void cpos_theme_init(void);                       /* reads the saved choice (NVS "os": theme, accent) */
const cpos_theme_t *cpos_theme(void);             /* current colours, never NULL */
void cpos_theme_set(int theme, int accent, int save);
const char *cpos_theme_name(int i);
const char *cpos_accent_name(int i);
void cpos_theme_fill(cpos_theme_api_t *t);        /* ABI minor 10 */
