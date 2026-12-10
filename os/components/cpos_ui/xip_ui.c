/*
 * System > XIP lab: the state of the flash code cache (xip.c), the switch, and the two actions that
 * matter while this is a spike: convert every installed app now, and clear everything. The numbers on
 * this screen are what to report back after trying it on the device (docs/memory.md).
 */
#include "ui.h"
#include "xip.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "theme.h"
#define C_ACC (cpos_theme()->acc)

static void convert_all(void) {
    DIR *d = opendir("/sdcard/apps");
    if (!d) { ui_message("XIP lab", "no /sdcard/apps"); return; }
    int ok = 0, bad = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        size_t l = strlen(e->d_name);
        if (l < 5 || e->d_name[0] == '.' || strcasecmp(e->d_name + l - 4, ".elf")) continue;
        char path[96], nm[24];
        snprintf(path, sizeof(path), "/sdcard/apps/%.80s", e->d_name);
        snprintf(nm, sizeof(nm), "%.23s", e->d_name);
        ui_status("Converting...", nm);
        if (cpos_xip_convert_file(path) == 0) ok++;
        else bad++;
    }
    closedir(d);
    char m[64];
    snprintf(m, sizeof(m), "%d in the cache, %d not converted", ok, bad);
    ui_message("XIP lab", m);
}

void xip_screen(void) {
    int sel = 0;
    for (;;) {
        cpos_xip_info_t i;
        cpos_xip_info(&i);
        ui_item_t it[13];
        int n = 0;
        snprintf(it[n].left, 48, "XIP mode");
        snprintf(it[n].right, 24, "%s", !i.region ? "unavailable" : cpos_xip_enabled() ? "on" : "off");
        it[n].color = C_ACC; n++;
        snprintf(it[n].left, 48, "Flash region");
        if (i.region) snprintf(it[n].right, 24, "0x%x %uK", (unsigned)i.base, (unsigned)(i.size / 1024));
        else snprintf(it[n].right, 24, "%.23s", i.why ? i.why : "?");
        it[n].color = 0; n++;
        snprintf(it[n].left, 48, "Code window"); snprintf(it[n].right, 24, "0x%08x", (unsigned)i.win); it[n].color = 0; n++;
        snprintf(it[n].left, 48, "Cached apps"); snprintf(it[n].right, 24, "%u  %uK", (unsigned)i.napps, (unsigned)(i.used / 1024)); it[n].color = 0; n++;
        snprintf(it[n].left, 48, "Launches: cache / converted"); snprintf(it[n].right, 24, "%u / %u", (unsigned)i.hits, (unsigned)i.misses); it[n].color = 0; n++;
        snprintf(it[n].left, 48, "Data block moved"); snprintf(it[n].right, 24, "%u", (unsigned)i.dmiss); it[n].color = 0; n++;
        snprintf(it[n].left, 48, "Conversions / failed / wipes"); snprintf(it[n].right, 24, "%u/%u/%u", (unsigned)i.convs, (unsigned)i.fails, (unsigned)i.wipes); it[n].color = 0; n++;
        snprintf(it[n].left, 48, "Last: %.20s (%s)", i.last_name[0] ? i.last_name : "-", i.last_mode ? "flash" : "RAM");
        snprintf(it[n].right, 24, "%uK %ums", (unsigned)(i.last_free / 1024), (unsigned)i.last_ms); it[n].color = 0; n++;
        snprintf(it[n].left, 48, "Last problem"); snprintf(it[n].right, 24, "%.23s", i.last_err[0] ? i.last_err : "-"); it[n].color = 0; n++;
        int conv = n;
        snprintf(it[n].left, 48, "Convert all installed apps"); it[n].right[0] = 0; it[n].color = C_ACC; n++;
        int lst = n;
        snprintf(it[n].left, 48, "Show cached apps"); it[n].right[0] = 0; it[n].color = C_ACC; n++;
        int clr = n;
        snprintf(it[n].left, 48, "Clear cache and reset"); it[n].right[0] = 0; it[n].color = C_ACC; n++;

        int s = ui_menu("XIP lab", it, n, sel, "enter: act   `: back");
        if (s < 0) return;
        sel = s;
        if (s == 0 && i.region) cpos_xip_set_enabled(!cpos_xip_enabled());
        else if (s == conv && i.region) convert_all();
        else if (s == lst) {
            static char txt[600];
            if (!cpos_xip_list(txt, sizeof(txt))) strlcat(txt, "nothing cached yet", sizeof(txt));
            ui_message("Cached apps", txt);
        } else if (s == clr && ui_confirm("Clear XIP cache", "Apps convert again on next launch")) cpos_xip_clear();
    }
}
