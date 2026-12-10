/* pet_core.h - the PET's experience rules (pure logic, no OS calls: tested on the host).
   The OS counts what the apps do (scans, port checks, BLE and mesh traffic...) and turns it into XP.
   The PET app only shows the result. */
#pragma once
#include <stdint.h>

enum { PE_WIFI = 0, PE_HOST, PE_PORT, PE_BANNER, PE_BLE, PE_MESH, PE_WEB, PE_APP, PE_COUNT };

#define PET_MAX_LEVEL 30

typedef struct {
    uint32_t xp;           /* total experience */
    uint32_t cnt[PE_COUNT]; /* how many of each event happened */
} pet_data;

typedef struct {
    uint32_t last[PE_COUNT]; /* ms of the last XP given for each kind */
    uint8_t seen[PE_COUNT];  /* 1 once that kind has given XP */
} pet_clock;

/* XP per event and the minimum ms between two XP awards of the same kind, so that a tight loop
   (or a held key) cannot farm levels. The counter still counts every event. */
static const struct { uint8_t xp; uint16_t cool_ms; } PET_RULE[PE_COUNT] __attribute__((unused)) = {
    {5, 3000},  /* PE_WIFI   a WiFi scan */
    {1, 300},   /* PE_HOST   ping / ARP of one host */
    {3, 800},   /* PE_PORT   a TCP port check */
    {2, 800},   /* PE_BANNER a service banner read */
    {2, 2000},  /* PE_BLE    a BLE scan or advertisement read */
    {4, 1000},  /* PE_MESH   a LoRa / mesh packet received */
    {2, 1500},  /* PE_WEB    an HTTP(S) request */
    {3, 60000}, /* PE_APP    an app run */
};

/* total XP needed to reach a level: 25 * (level-1)^2  ->  Lv2 25, Lv5 400, Lv10 2025, Lv30 21025 */
static inline uint32_t pet_xp_at(int level) {
    if (level <= 1) return 0;
    if (level > PET_MAX_LEVEL) level = PET_MAX_LEVEL;
    return 25u * (uint32_t)(level - 1) * (uint32_t)(level - 1);
}

static inline int pet_level(uint32_t xp) {
    int l = 1;
    while (l < PET_MAX_LEVEL && xp >= pet_xp_at(l + 1)) l++;
    return l;
}

/* Registers one event. Returns the XP it gave (0 while the kind is cooling down or out of range). */
static inline uint32_t pet_award(pet_data *d, pet_clock *c, int kind, uint32_t now_ms) {
    if (kind < 0 || kind >= PE_COUNT) return 0;
    if (d->cnt[kind] < 0xFFFFFFFFu) d->cnt[kind]++;
    if (c->seen[kind] && (uint32_t)(now_ms - c->last[kind]) < PET_RULE[kind].cool_ms) return 0;
    uint32_t cap = pet_xp_at(PET_MAX_LEVEL);
    uint32_t gain = PET_RULE[kind].xp;
    if (d->xp + gain > cap) gain = d->xp >= cap ? 0 : cap - d->xp;
    d->xp += gain;
    c->last[kind] = now_ms;
    c->seen[kind] = 1;
    return gain;
}

/* ---- what the PET shows: titles, battle chips and phrases ---------------------------------- */
static inline const char *pet_title(int level) {
    if (level >= 30) return "Mega Navi";
    if (level >= 25) return "Style Navi";
    if (level >= 20) return "Elite Navi";
    if (level >= 15) return "Net Saver";
    if (level >= 10) return "Hacker";
    if (level >= 5) return "Net Agent";
    return "NetNavi";
}

static inline const char *pet_kind_name(int k) {
    static const char *const n[PE_COUNT] = {"Redes WiFi", "Equipos", "Puertos", "Banners", "BLE", "Malla mesh", "Web", "Apps"};
    return k >= 0 && k < PE_COUNT ? n[k] : "?";
}

/* A chip opens when its counter reaches `need`, or when the PET reaches level `need` (kind -1). */
typedef struct { const char *name, *what; int8_t kind; uint16_t need; } pet_chip;
#define PET_CHIPS 10
static inline const pet_chip *pet_chip_at(int i) {
    static const pet_chip c[PET_CHIPS] = {
        {"Cannon", "Primer escaneo WiFi", PE_WIFI, 1},
        {"AreaGrab", "Sondear 50 equipos", PE_HOST, 50},
        {"Sword", "Revisar 100 puertos", PE_PORT, 100},
        {"Recov10", "Abrir 20 apps", PE_APP, 20},
        {"WideShot", "10 consultas web", PE_WEB, 10},
        {"Invis", "Ver 50 senales BLE", PE_BLE, 50},
        {"Barrier", "25 paquetes mesh", PE_MESH, 25},
        {"ProgAdv", "Llegar al nivel 10", -1, 10},
        {"MegaChip", "Llegar al nivel 20", -1, 20},
        {"GigaChip", "Llegar al nivel 30", -1, 30},
    };
    return &c[i < 0 ? 0 : i >= PET_CHIPS ? PET_CHIPS - 1 : i];
}
static inline int pet_chip_have(const pet_chip *c, int level, const uint32_t *cnt) {
    if (c->kind < 0) return level;
    return (int)(cnt[c->kind] > 65535u ? 65535u : cnt[c->kind]);
}
static inline int pet_chip_open(const pet_chip *c, int level, const uint32_t *cnt) {
    return pet_chip_have(c, level, cnt) >= c->need;
}
static inline int pet_chips_open(int level, const uint32_t *cnt) {
    int n = 0;
    for (int i = 0; i < PET_CHIPS; i++) n += pet_chip_open(pet_chip_at(i), level, cnt);
    return n;
}

/* Mood: from what grew since the PET screen was last opened. `delta` is per kind. */
enum { PM_BORED = 0, PM_HAPPY, PM_LEVELUP };
typedef struct { int mood; int kind; } pet_pick;

static inline pet_pick pet_mood(int level_up, const uint32_t *delta) {
    pet_pick p = {PM_BORED, -1};
    if (level_up) { p.mood = PM_LEVELUP; return p; }
    uint32_t bv = 0;
    for (int k = 0; k < PE_COUNT; k++)
        if (k != PE_APP && delta[k] > bv) { bv = delta[k]; p.kind = k; p.mood = PM_HAPPY; }
    return p;
}

/* rnd picks one of the variants so it does not repeat itself */
static inline const char *pet_phrase(pet_pick p, uint32_t rnd) {
    static const char *const bored[4] = {"Hace rato que no hacemos nada. Jack in?", "Conexion estable... y aburrida.",
                                         "Dame algo que escanear, operador.", "Sin virus a la vista. Por ahora."};
    static const char *const lvl[3] = {"Subi de nivel! Mi poder aumento!", "Nuevo nivel! Listo para mas datos.",
                                       "Upgrade completo, operador!"};
    static const char *const k[PE_COUNT][2] = {
        {"Redes detectadas. Hay mucho aire por explorar!", "Escaneo WiFi listo. Cuantas senales!"},
        {"Equipos en la red. Todos bajo control.", "Nuevos hosts. Buen rastreo!"},
        {"Puertos al descubierto. Cuidado con los virus!", "Revisamos las puertas de la red."},
        {"Banners leidos. Ya sabemos quien es quien.", "Cada servicio dice su nombre."},
        {"Senales BLE cerca. Ojos abiertos!", "Hay mucho Bluetooth ahi afuera."},
        {"La malla mesh responde. Buena senal!", "Nodos conectados. Nadie queda solo."},
        {"Datos de la web descargados. Todo limpio.", "La nube contesto. Sin virus."},
        {"Gran trabajo hoy, operador!", "Vamos por otro programa."},
    };
    if (p.mood == PM_LEVELUP) return lvl[rnd % 3];
    if (p.mood == PM_BORED || p.kind < 0 || p.kind >= PE_COUNT) return bored[rnd % 4];
    return k[p.kind][rnd % 2];
}
