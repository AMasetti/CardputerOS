#pragma once
/*
 * XIP cache: app code runs from flash instead of RAM.
 *
 * The flash behind the last partition (about 1.9 MB on the production table) is used as a cache of
 * pre-relocated app code. An app that is not in it yet is converted on its first launch, straight
 * from the .elf on the SD card, so nothing has to be installed or updated by hand. The cache is
 * mapped once at boot through the MMU; an app's code then executes through the instruction cache
 * and no longer takes any RAM. Everything that cannot be done (no region, a mismatch, a crash)
 * falls back to the RAM loader, which stays exactly as it was.
 *
 * Details and limits: docs/memory.md.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "elf32.h"
#include "loader.h"

typedef struct {
    bool region;            /* a usable flash region is mapped */
    const char *why;        /* when not: the reason */
    uint32_t base, size;    /* physical flash region */
    uint32_t win;           /* where the OS mapped it (instruction bus) */
    uint32_t used, napps;   /* bytes used in the region, cached apps */
    uint32_t hits, misses;  /* launches served from the cache / needing a conversion */
    uint32_t dmiss;         /* data block landed at another address than the one the code was built for */
    uint32_t convs, fails, wipes;
    char last_name[24];
    int last_mode;          /* 0 RAM, 1 flash */
    uint32_t last_free, last_ms, last_code;
    char last_err[40];
} cpos_xip_info_t;

void cpos_xip_init(void);                /* once, early in app_main (after nvs_flash_init) */
bool cpos_xip_enabled(void);
void cpos_xip_set_enabled(bool on);
void cpos_xip_info(cpos_xip_info_t *out);

/* Used by cpos_load: try to run the app's code from the cache. data_base is the already allocated
 * data block. 0 when img now points at flash code, -1 to use the RAM loader. */
int cpos_xip_attach(FILE *f, const Elf32_Ehdr_t *eh, const Elf32_Phdr_t *code, const Elf32_Phdr_t *data,
                    const char *path, void *data_base, cpos_image_t *img);

/* Lab: build the cache entry of one .elf now. 0 on success (or already cached). */
int cpos_xip_convert_file(const char *path);
void cpos_xip_clear(void);               /* forget every entry and the crash blacklist */
int cpos_xip_list(char *out, size_t n);  /* one line per cached app */

/* runner bookkeeping */
void cpos_xip_note_launch(const char *name, int xip, uint32_t free_heap, uint32_t ms, uint32_t code);
void cpos_xip_note_crash(const char *name); /* an app that ran from flash took the system down */
void cpos_xip_note_ok(void);                 /* one ran from flash and ended cleanly */
