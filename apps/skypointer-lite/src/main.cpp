// Buscador de cielo lite para M5Stack Cardputer-Adv
//
// Variante mínima de skypointer: sólo estrellas del catálogo y el Sol, en su posición real (azimut y
// altura) según el GPS (posición y hora UTC) y la actitud del equipo (IMU). Sin satélites, tráfico
// aéreo, constelaciones ni red.
//
// El BMI270 no tiene magnetómetro: la inclinación sale de la gravedad y no deriva, pero el rumbo hay
// que fijarlo a mano y deriva de a poco con el giróscopo.
//
//   n          fijar el norte: el borde de arriba (o la parte de atrás, si lo tenés parado) apunta al norte
//   enter      fijar el rumbo apuntando a la referencia que propone la app (el Sol o una estrella)
//   ,  .       mover el cielo 1° a la izquierda / derecha (se repite si la dejás apretada)
//   c          recalibrar el giróscopo (dejalo quieto)
//   x          cambiar la orientación del sensor si los ejes no coinciden
//
// Solo usa la ABI del OS (cpos_api): pantalla, IMU, GNSS del Cap LoRa-1262 y prefs.
// La astronomía está en astro.cpp (verificada contra PyEphem en skypointer/tools/verify_astro.py).

#include <Arduino.h>
#include <cpos/abi.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "gnss.h" // lector NMEA compartido con Meshtastic (apps/meshtastic/src)
#include "astro.h"
#include "catalog.h"

#ifndef APP_VERSION
#define APP_VERSION "dev"
#endif

#define GFX (cpos_api->gfx)

static constexpr float RAD = M_PI / 180.0f;
static constexpr float DEGF = 180.0f / M_PI;
static constexpr int W = 240, H = 135, CX = 120, CY = 67;
static constexpr float FOCAL = 230.5f; // 120 px / tan(27,5°): 55° de campo horizontal

// --- Colores (RGB565) -------------------------------------------------------------------------
static constexpr uint32_t rgb(int r, int g, int b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
static constexpr uint32_t C_BG = rgb(4, 6, 14);
static constexpr uint32_t C_GROUND = rgb(14, 12, 12);
static constexpr uint32_t C_DIM = rgb(100, 110, 130);
static constexpr uint32_t C_TEXT = rgb(230, 235, 245);
static constexpr uint32_t C_RED = rgb(255, 70, 60);
static constexpr uint32_t C_GREEN = rgb(70, 225, 120);
static constexpr uint32_t C_YELLOW = rgb(255, 205, 50);
static constexpr uint32_t C_ACCENT = rgb(80, 170, 255);
static constexpr uint32_t C_HORIZON = rgb(70, 110, 80);
static constexpr uint32_t C_NAME = rgb(120, 140, 175);

// --- Estado general -----------------------------------------------------------------------------

static cpos_canvas_t *cv = nullptr, *scr = nullptr;
static uint8_t axisMap = 0; // 0..7: giro de 90° en Z y volteo del sensor
static int prefsH = -1;

static char toast[56] = "";
static uint32_t toastUntil = 0;

static void showToast(const char *msg)
{
    snprintf(toast, sizeof(toast), "%s", msg);
    toastUntil = millis() + 2500;
}

static float wrap2pi(float a)
{
    while (a < 0) a += 2 * M_PI;
    while (a >= 2 * M_PI) a -= 2 * M_PI;
    return a;
}

static void txt(const char *s, int x, int y, uint32_t col, int datum = 0, int font = CPOS_FONT_JP12)
{
    GFX.set_font(cv, font);
    GFX.set_text_datum(cv, datum);
    GFX.set_text_color(cv, col, 0, 0);
    GFX.draw_string(cv, s, x, y);
}
enum { TL = 0, TC = 1, TR = 2, ML = 4, MC = 5, MR = 6, BL = 8, BC = 9, BR = 10 };

static void present()
{
    if (cv != scr) GFX.push(cv, scr, 0, 0, -1);
}

// --- Prefs (namespace skypointer) ----------------------------------------------------------------
static bool prefGet32(const char *key, int32_t &v)
{
    size_t n = 4;
    int32_t t;
    if (prefsH < 0 || cpos_api->prefs.get(prefsH, key, 0, &t, &n) != 0 || n != 4) return false;
    v = t;
    return true;
}
static void prefSet32(const char *key, int32_t v)
{
    if (prefsH >= 0) cpos_api->prefs.set(prefsH, key, CPOS_NVS_I32, &v, 4);
}

// --- Filtro de Mahony (el de la brújula) --------------------------------------------------------
// q lleva del cuerpo (X derecha, Y hacia el borde de arriba, Z saliendo de la pantalla) al mundo
// (Z hacia arriba). Solo el acelerómetro corrige, así que el error nunca tiene componente vertical:
// no toca el rumbo.
static float q0 = 1, q1 = 0, q2 = 0, q3 = 0;
static float kp = 1.0f;

static void mahony(float gx, float gy, float gz, float ax, float ay, float az, float dt)
{
    float n = sqrtf(ax * ax + ay * ay + az * az);
    if (n > 0.7f && n < 1.3f) { // con mucho sacudón el acelerómetro no mide la gravedad
        ax /= n, ay /= n, az /= n;
        float vx = 2 * (q1 * q3 - q0 * q2);
        float vy = 2 * (q0 * q1 + q2 * q3);
        float vz = q0 * q0 - q1 * q1 - q2 * q2 + q3 * q3;
        gx += kp * (ay * vz - az * vy);
        gy += kp * (az * vx - ax * vz);
        gz += kp * (ax * vy - ay * vx);
    }
    float a = q0, b = q1, c = q2;
    float h = 0.5f * dt;
    q0 += (-b * gx - c * gy - q3 * gz) * h;
    q1 += (a * gx + c * gz - q3 * gy) * h;
    q2 += (a * gy - b * gz + q3 * gx) * h;
    q3 += (a * gz + b * gy - c * gx) * h;
    n = 1.0f / sqrtf(q0 * q0 + q1 * q1 + q2 * q2 + q3 * q3);
    q0 *= n, q1 *= n, q2 *= n, q3 *= n;
}

struct Mat {
    float m[3][3];
};

static Mat R; // cuerpo -> mundo del filtro (el rumbo del mundo es arbitrario)

static Mat rotation()
{
    Mat r;
    r.m[0][0] = 1 - 2 * (q2 * q2 + q3 * q3);
    r.m[0][1] = 2 * (q1 * q2 - q0 * q3);
    r.m[0][2] = 2 * (q1 * q3 + q0 * q2);
    r.m[1][0] = 2 * (q1 * q2 + q0 * q3);
    r.m[1][1] = 1 - 2 * (q1 * q1 + q3 * q3);
    r.m[1][2] = 2 * (q2 * q3 - q0 * q1);
    r.m[2][0] = 2 * (q1 * q3 - q0 * q2);
    r.m[2][1] = 2 * (q2 * q3 + q0 * q1);
    r.m[2][2] = 1 - 2 * (q1 * q1 + q2 * q2);
    return r;
}

// --- Sensor ---------------------------------------------------------------------------------------
static float bias[3] = {0, 0, 0}; // sesgo del giróscopo (°/s)
static bool calibrating = true;
static int calN = 0;
static float calSum[3];
static constexpr int CAL_SAMPLES = 150;
static uint32_t stillSince = 0, lastUs = 0;

// Lleva un vector de los ejes del chip a los ejes del Cardputer.
static void mapAxes(float &x, float &y, float &z)
{
    for (int i = 0; i < (axisMap & 3); ++i) {
        float t = x;
        x = -y;
        y = t;
    }
    if (axisMap & 4) x = -x, z = -z;
}

static void startCalibration()
{
    calibrating = true;
    calN = 0;
    memset(calSum, 0, sizeof(calSum));
    kp = 8.0f; // converge rápido a la gravedad mientras está quieto
}

// Rumbo crudo (en el mundo del filtro): hacia dónde apunta el borde de arriba, o la parte de atrás
// cuando lo tenés parado. La suma de las dos proyecciones horizontales pasa suave de un caso al otro.
static float rawHeading(const Mat &r)
{
    return atan2f(r.m[0][1] - r.m[0][2], r.m[1][1] - r.m[1][2]);
}

static void readImu()
{
    if (!cpos_api->imu.update()) return;
    float ax, ay, az, gx, gy, gz;
    cpos_api->imu.accel(&ax, &ay, &az);
    cpos_api->imu.gyro(&gx, &gy, &gz);
    mapAxes(ax, ay, az);
    mapAxes(gx, gy, gz);

    uint32_t now = micros();
    float dt = lastUs ? (now - lastUs) * 1e-6f : 0.01f;
    lastUs = now;
    if (dt > 0.1f) dt = 0.1f;

    if (calibrating) {
        // Si se mueve, empieza de nuevo.
        if (calN > 0) {
            float g[3] = {gx, gy, gz}, mg = 0;
            for (int i = 0; i < 3; ++i) mg = fmaxf(mg, fabsf(g[i] - calSum[i] / calN));
            if (mg > 4.0f) calN = 0, memset(calSum, 0, sizeof(calSum));
        }
        calSum[0] += gx, calSum[1] += gy, calSum[2] += gz;
        ++calN;
        if (calN >= CAL_SAMPLES) {
            for (int i = 0; i < 3; ++i) bias[i] = calSum[i] / calN;
            calibrating = false;
            kp = 1.0f;
        }
    } else {
        // Quieto un rato: va afinando el sesgo de a poco.
        float m = fabsf(gx - bias[0]) + fabsf(gy - bias[1]) + fabsf(gz - bias[2]);
        float an = sqrtf(ax * ax + ay * ay + az * az);
        uint32_t ms = millis();
        if (m < 1.5f && fabsf(an - 1) < 0.03f) {
            if (!stillSince) stillSince = ms;
            if (ms - stillSince > 500) {
                bias[0] += 0.002f * (gx - bias[0]);
                bias[1] += 0.002f * (gy - bias[1]);
                bias[2] += 0.002f * (gz - bias[2]);
            }
        } else {
            stillSince = 0;
        }
    }

    float bx = calibrating ? 0 : bias[0], by = calibrating ? 0 : bias[1], bz = calibrating ? 0 : bias[2];
    if (calibrating) gx = gy = gz = 0; // mientras calibra solo cuenta la gravedad
    mahony((gx - bx) * RAD, (gy - by) * RAD, (gz - bz) * RAD, ax, ay, az, dt);
    R = rotation();
}

// --- Rumbo: del mundo del filtro al ENU --------------------------------------------------------------
// bearing_ENU = bearing_mundo - yawOff. Renu lleva del cuerpo a ENU (x = Este, y = Norte, z = Arriba).
static float yawOff = 0;
static bool yawSet = false;
static uint32_t yawFixAt = 0;
static float yawBase = 0;                     // error con el que quedó el último ajuste (°)
static constexpr float DRIFT_DPS = 0.02f;     // deriva estimada del giróscopo ya calibrado (°/s)
static Mat Renu;

static void updateRenu()
{
    float c = cosf(yawOff), s = sinf(yawOff);
    for (int j = 0; j < 3; ++j) {
        Renu.m[0][j] = c * R.m[0][j] - s * R.m[1][j];
        Renu.m[1][j] = s * R.m[0][j] + c * R.m[1][j];
        Renu.m[2][j] = R.m[2][j];
    }
}

static float yawError()
{
    return yawBase + DRIFT_DPS * (millis() - yawFixAt) * 0.001f;
}

// Vector ENU -> coordenadas de pantalla. d > 0: el punto está delante del equipo.
static bool project(float e, float n, float u, float &px, float &py, float &d)
{
    float xb = Renu.m[0][0] * e + Renu.m[1][0] * n + Renu.m[2][0] * u;
    float yb = Renu.m[0][1] * e + Renu.m[1][1] * n + Renu.m[2][1] * u;
    d = -(Renu.m[0][2] * e + Renu.m[1][2] * n + Renu.m[2][2] * u); // boresight = -Z
    if (d < 0.03f) return false;
    px = CX + FOCAL * xb / d;
    py = CY - FOCAL * yb / d;
    return true;
}

static void enuFromAzAlt(float az, float alt, float &e, float &n, float &u)
{
    float ca = cosf(alt);
    e = ca * sinf(az);
    n = ca * cosf(az);
    u = sinf(alt);
}

// --- Hora y posición ---------------------------------------------------------------------------------
static uint32_t lastU = 0, lastUms = 0;
static bool secTick = false;
static double obsLat = 0, obsLon = 0;
static bool havePos = false, posLive = false;
static int32_t savedLat = 0, savedLon = 0;
static uint32_t lastSave = 0;

static void tickTime()
{
    uint32_t u = nowUnix();
    if (u != lastU) {
        lastU = u;
        lastUms = millis();
        secTick = true;
    }
}

static double jdNow()
{
    uint32_t ms = millis() - lastUms;
    if (ms > 999) ms = 999;
    return (lastU + ms * 0.001) / 86400.0 + 2440587.5; // UTC; la diferencia con UT1 no se ve
}

static void updatePosition()
{
    posLive = G.fix;
    if (G.fix) {
        obsLat = G.lat * 1e-7;
        obsLon = G.lon * 1e-7;
        havePos = true;
        // guarda la última posición para cuando no haya fix (cada tanto y si se movió)
        if (!lastSave || millis() - lastSave > 60000) {
            if (labs((long)G.lat - savedLat) > 5000 || labs((long)G.lon - savedLon) > 5000) {
                savedLat = G.lat, savedLon = G.lon;
                prefSet32("lat", savedLat);
                prefSet32("lon", savedLon);
            }
            lastSave = millis() ? millis() : 1;
        }
    }
}

// --- Estrellas, nombres y colores -------------------------------------------------------------------
// El catálogo está ordenado de la más brillante a la más débil: estos son los índices de las que
// llevan nombre (identificadas por su ascensión recta y declinación).
static const char *const STAR_NAME[48] = {
    "Sirio", "Canopus", "Arturo", "Rigil Kent.", "Vega", "Capella", "Rigel", "Procyon", "Achernar", "Betelgeuse",
    "Hadar", "Altair", "Acrux", "Aldebarán", nullptr, "Spica", "Antares", "Pólux", "Fomalhaut", "Mimosa",
    "Deneb", nullptr, "Régulus", "Adhara", "Cástor", "Gacrux", "Shaula", "Bellatrix", "Elnath", "Miaplacidus",
    "Alnilam", "Alnair", "Alnitak", nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, "Polaris"};

// Un color por nivel de brillo. El catálogo ya no guarda el índice de color
// (cada byte del bloque de datos cuesta RAM al cargar), así que va un blanco tibio.
static uint16_t starCol[4];

static void buildPalette()
{
    static const float lvl[4] = {0.42f, 0.62f, 0.82f, 1.0f};
    for (int l = 0; l < 4; ++l)
        starCol[l] = rgb((int)(255 * lvl[l]), (int)(245 * lvl[l]), (int)(225 * lvl[l]));
}

// --- Cielo: marco de horizonte, Sol, referencia -----------------------------------------------------
static sky::HorizonFrame hf;
static bool frameOk = false;
static float sunE, sunN, sunU, sunAltDeg, sunAzDeg;

struct Ref {
    int kind = 0; // 0 ninguna, 1 Sol, 2 estrella
    int idx = -1;
    float e = 0, n = 0, u = 0;
    float az = 0, alt = 0; // grados
    char name[20] = "";
} ref;

static void updateSky(double jd)
{
    hf.update(jd, obsLat, obsLon);
    frameOk = true;

    double ra, dec, az, alt;
    float x, y, z;
    sky::sun(jd, ra, dec);
    sky::toUnit(ra, dec, x, y, z);
    hf.altAz(x, y, z, az, alt);
    sunAzDeg = (float)(az * DEGF);
    sunAltDeg = (float)(alt * DEGF);
    alt += sky::refraction(alt); // el Sol se ve más alto que su posición geométrica
    enuFromAzAlt((float)az, (float)alt, sunE, sunN, sunU);

    // referencia para fijar el rumbo: el Sol si está alto, si no la estrella más brillante sobre 20°
    ref.kind = 0;
    if (sunAltDeg > 10.0f) {
        ref.kind = 1;
        ref.e = sunE, ref.n = sunN, ref.u = sunU;
        ref.az = sunAzDeg, ref.alt = sunAltDeg;
        snprintf(ref.name, sizeof(ref.name), "el Sol");
    } else {
        for (int i = 0; i < SKY_STAR_COUNT; ++i) {
            const SkyStar &s = SKY_STARS[i];
            float e, n, u;
            hf.vec(s.x / 32767.0f, s.y / 32767.0f, s.z / 32767.0f, e, n, u);
            if (u > 0.342f) { // sen 20°
                ref.kind = 2, ref.idx = i;
                ref.e = e, ref.n = n, ref.u = u;
                ref.az = wrap2pi(atan2f(e, n)) * DEGF;
                ref.alt = asinf(fminf(1.0f, u)) * DEGF;
                if (i < 48 && STAR_NAME[i]) snprintf(ref.name, sizeof(ref.name), "%s", STAR_NAME[i]);
                else snprintf(ref.name, sizeof(ref.name), "mag %.1f", (s.mag10 - 20) * 0.1f);
                break;
            }
        }
    }
}

// --- Dibujo del cielo ----------------------------------------------------------------------------------
static float Mst[3][3]; // J2000 (int16 de catálogo) -> cuerpo, con la escala 1/32767
static float Hz[3][3];  // J2000 -> ENU

static void buildStarMatrix()
{
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            float s = 0;
            for (int k = 0; k < 3; ++k) s += Renu.m[k][i] * hf.toHorizon.m[k][j];
            Mst[i][j] = s * (1.0f / 32767.0f);
            Hz[i][j] = hf.toHorizon.m[i][j];
        }
}

static inline bool bodyProject(const int16_t *v, float &px, float &py, float &zd)
{
    float x = v[0], y = v[1], z = v[2];
    float xb = Mst[0][0] * x + Mst[0][1] * y + Mst[0][2] * z;
    float yb = Mst[1][0] * x + Mst[1][1] * y + Mst[1][2] * z;
    zd = -(Mst[2][0] * x + Mst[2][1] * y + Mst[2][2] * z);
    if (zd < 0.03f) return false;
    px = CX + FOCAL * xb / zd;
    py = CY - FOCAL * yb / zd;
    return true;
}

static inline bool onScreen(float px, float py, float m = 0)
{
    return px >= -m && px < W + m && py >= -m && py < H + m;
}

static void drawStars()
{
    for (int i = 0; i < SKY_STAR_COUNT; ++i) {
        const SkyStar &s = SKY_STARS[i];
        int16_t v[3] = {s.x, s.y, s.z};
        float px, py, zd;
        if (!bodyProject(v, px, py, zd) || !onScreen(px, py)) continue;
        int m10 = s.mag10 - 20;
        int lv = m10 < 20 ? 3 : m10 < 35 ? 2 : m10 < 50 ? 1 : 0;
        float up = Hz[2][0] * s.x + Hz[2][1] * s.y + Hz[2][2] * s.z; // bajo el horizonte se apagan
        if (up < 0) lv = 0;
        uint32_t col = starCol[lv];
        int x = (int)px, y = (int)py;
        if (m10 < 10) GFX.circle(cv, x, y, 1, col, 1);
        else if (m10 < 30) GFX.rect(cv, x, y, 2, 2, col, 1);
        else GFX.pixel(cv, x, y, col);
        if (i < 48 && STAR_NAME[i]) txt(STAR_NAME[i], x + 5, y - 6, C_NAME);
    }
}

static void drawSun()
{
    float px, py, d;
    if (!project(sunE, sunN, sunU, px, py, d) || !onScreen(px, py, 12)) return;
    int x = (int)px, y = (int)py;
    GFX.circle(cv, x, y, 9, rgb(70, 55, 10), 0);
    GFX.circle(cv, x, y, 7, rgb(120, 95, 15), 0);
    GFX.circle(cv, x, y, 4, rgb(255, 225, 90), 1);
    txt("Sol", x + 11, y - 6, C_YELLOW);
}

static void drawHorizon()
{
    // línea del horizonte (0°), de 5 en 5° de azimut; marcas cada 30°
    float ppx = 0, ppy = 0;
    bool prev = false;
    for (int a = 0; a <= 360; a += 5) {
        float e, n, u, px, py, d;
        enuFromAzAlt(a * RAD, 0, e, n, u);
        bool ok = project(e, n, u, px, py, d);
        if (ok && prev) GFX.line(cv, (int)ppx, (int)ppy, (int)px, (int)py, C_HORIZON);
        prev = ok, ppx = px, ppy = py;
        if (ok && a % 30 == 0 && a < 360 && px > 6 && px < W - 6 && py > 16 && py < H - 16) {
            GFX.line(cv, (int)px, (int)py - 4, (int)px, (int)py + 4, C_HORIZON);
            static const char *card[12] = {"N", "30", "60", "E", "120", "150", "S", "210", "240", "O", "300", "330"};
            const char *s = card[a / 30];
            txt(s, (int)px, (int)py - 6, a % 90 == 0 ? (a == 0 ? C_RED : C_TEXT) : C_DIM, BC);
        }
    }
}

static void drawRefMarker()
{
    if (!ref.kind) return;
    float px, py, d;
    if (project(ref.e, ref.n, ref.u, px, py, d) && onScreen(px, py, 4)) {
        GFX.circle(cv, (int)px, (int)py, 11, C_GREEN, 0);
        return;
    }
    // fuera de pantalla: una flecha en el borde hacia donde está
    float xb = Renu.m[0][0] * ref.e + Renu.m[1][0] * ref.n + Renu.m[2][0] * ref.u;
    float yb = Renu.m[0][1] * ref.e + Renu.m[1][1] * ref.n + Renu.m[2][1] * ref.u;
    float l = sqrtf(xb * xb + yb * yb);
    if (l < 1e-4f) return;
    float dx = xb / l, dy = -yb / l;
    int ax = CX + (int)(dx * 106), ay = CY + (int)(dy * 56);
    float nx = -dy, ny = dx;
    GFX.triangle(cv, ax + (int)(dx * 6), ay + (int)(dy * 6), ax + (int)(nx * 4), ay + (int)(ny * 4),
                 ax - (int)(nx * 4), ay - (int)(ny * 4), C_GREEN, 1);
}

// --- Pantallas -------------------------------------------------------------------------------------------
static void clock3(char *buf, size_t n, uint32_t u)
{
    uint32_t s = u % 86400;
    snprintf(buf, n, "%02u:%02u:%02uZ", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
}

static void renderWaiting(bool timeOk)
{
    GFX.fill(cv, C_BG);
    txt("Buscador de cielo", 120, 22, C_TEXT, MC, CPOS_FONT_JP16);
    txt("Esperando hora y posición", 120, 44, C_YELLOW, MC);
    char b[48];
    if (!G.up) snprintf(b, sizeof(b), "GPS: sin módulo (Cap LoRa-1262)");
    else if (G.fix) snprintf(b, sizeof(b), "GPS: posición lista · %u sat", G.sats);
    else snprintf(b, sizeof(b), "GPS: buscando · %u sat", G.sats);
    txt(b, 120, 66, G.fix ? C_GREEN : C_DIM, MC);
    snprintf(b, sizeof(b), "Hora: %s", timeOk ? "lista" : "sin hora");
    txt(b, 120, 82, timeOk ? C_GREEN : C_DIM, MC);
    snprintf(b, sizeof(b), "Posición: %s", havePos ? (posLive ? "GPS" : "guardada") : "ninguna");
    txt(b, 120, 98, havePos ? C_GREEN : C_DIM, MC);
}

static void renderCalibration()
{
    GFX.fill(cv, C_BG);
    txt("Calibrando el giróscopo", 120, 46, C_TEXT, MC, CPOS_FONT_JP16);
    txt("Dejalo quieto sobre la mesa", 120, 68, C_DIM, MC);
    GFX.round_rect(cv, 40, 84, 160, 8, 4, rgb(26, 32, 46), 1);
    int w = 160 * calN / CAL_SAMPLES;
    GFX.round_rect(cv, 40, 84, w < 8 ? 8 : w, 8, 4, C_ACCENT, 1);
    if (!cpos_api->imu.enabled()) txt("No se encontró el sensor (IMU)", 120, 110, C_RED, MC);
}

static void renderHud()
{
    // dirección del boresight (-Z del cuerpo)
    float be = -Renu.m[0][2], bn = -Renu.m[1][2], bu = -Renu.m[2][2];
    float az = wrap2pi(atan2f(be, bn)) * DEGF, alt = asinf(fmaxf(-1.0f, fminf(1.0f, bu))) * DEGF;
    char b[48];
    snprintf(b, sizeof(b), "AZ %03d°  ALT %+d°", (int)lroundf(az) % 360, (int)lroundf(alt));
    txt(b, 4, 2, C_TEXT);
    clock3(b, sizeof(b), lastU);
    txt(b, 236, 2, C_TEXT, TR);
    snprintf(b, sizeof(b), "Estrellas · GPS %u", G.sats);
    txt(b, 4, 15, posLive ? C_ACCENT : C_YELLOW);
    if (!posLive) txt("pos guardada", 236, 15, C_YELLOW, TR);

    // cruz central
    GFX.hline(cv, CX - 8, CY, 5, C_TEXT);
    GFX.hline(cv, CX + 4, CY, 5, C_TEXT);
    GFX.vline(cv, CX, CY - 8, 5, C_TEXT);
    GFX.vline(cv, CX, CY + 4, 5, C_TEXT);

    // pie: aviso, o la referencia que propone la app
    if (millis() < toastUntil) {
        txt(toast, 4, 134, C_ACCENT, BL);
    } else if (!yawSet) {
        txt("Fijá el rumbo: n (norte) o enter", 4, 134, C_YELLOW, BL);
    } else if (ref.kind) {
        snprintf(b, sizeof(b), "enter: %s (az %d° alt %d°)", ref.name, (int)lroundf(ref.az), (int)lroundf(ref.alt));
        txt(b, 4, 134, C_DIM, BL);
    }
    if (yawSet) {
        float e = yawError();
        snprintf(b, sizeof(b), "rumbo ±%d°", (int)ceilf(e));
        txt(b, 236, 134, e < 2.0f ? C_GREEN : e < 5.0f ? C_YELLOW : C_RED, BR);
    } else if (ref.kind) {
        snprintf(b, sizeof(b), "ref: %s", ref.name);
        txt(b, 236, 134, C_DIM, BR);
    }
}

static void render()
{
    if (calibrating) {
        renderCalibration();
        present();
        return;
    }
    bool timeOk = lastU != 0;
    if (!timeOk || !havePos || !frameOk) {
        renderWaiting(timeOk);
        present();
        return;
    }
    updateRenu();
    GFX.fill(cv, C_BG);
    // el suelo, apenas más oscuro: una franja bajo el horizonte del centro de la pantalla
    buildStarMatrix();
    drawHorizon();
    drawStars();
    drawSun();
    drawRefMarker();
    renderHud();
    present();
}

// --- Teclado --------------------------------------------------------------------------------------------
static cpos_kbd_t kb, kbPrev;
static char repKey = 0;
static uint32_t repAt = 0;

static bool hasKey(const cpos_kbd_t &k, char c)
{
    for (int i = 0; i < k.count && i < CPOS_KBD_MAX_KEYS; ++i)
        if (k.keys[i] == c || k.keys[i] == (char)toupper(c)) return true;
    return false;
}

static void nudgeYaw(float deg)
{
    yawOff = wrap2pi(yawOff + deg * RAD); // una corrección a mano no cambia el error estimado
}

static void fixNorth()
{
    if (calibrating) return;
    yawOff = rawHeading(R); // el borde de arriba (o la parte de atrás) queda al norte
    yawSet = true;
    yawFixAt = millis();
    yawBase = 3.0f; // a ojo: ±3°
    showToast("Norte fijado");
}

static void fixReference()
{
    if (calibrating || !ref.kind || !frameOk) return;
    // dirección del boresight en el mundo del filtro
    float bx = -R.m[0][2], by = -R.m[1][2], bz = -R.m[2][2];
    if (bx * bx + by * by < 0.04f) { showToast("Apuntá más lejos del cenit"); return; }
    float bw = atan2f(bx, by);
    yawOff = wrap2pi(bw - ref.az * RAD);
    yawSet = true;
    yawFixAt = millis();
    float altErr = fabsf(asinf(fmaxf(-1.0f, fminf(1.0f, bz))) * DEGF - ref.alt); // qué tan bien apuntaste
    yawBase = fmaxf(0.5f, fminf(altErr, 10.0f));
    char b[56];
    snprintf(b, sizeof(b), "Rumbo fijado en %s (altura ±%.1f°)", ref.name, altErr);
    showToast(b);
}

static void onKey(char c)
{
    switch (c) {
    case 'n': fixNorth(); break;
    case ',': case '<': nudgeYaw(-1); break;
    case '.': case '>': nudgeYaw(+1); break;
    case 'c': startCalibration(); break;
    case 'x': {
        axisMap = (axisMap + 1) % 8;
        if (prefsH >= 0) {
            uint8_t v = axisMap;
            cpos_api->prefs.set(prefsH, "axis", CPOS_NVS_U8, &v, 1);
        }
        char b[40];
        snprintf(b, sizeof(b), "Orientación del sensor %d/8", axisMap + 1);
        showToast(b);
        startCalibration();
        break;
    }
    }
}

static void handleKeys()
{
    kbPrev = kb;
    cpos_api->kbd_state(&kb);
    if (kb.enter && !kbPrev.enter) fixReference();
    uint32_t now = millis();
    bool repHeld = false;
    for (int i = 0; i < kb.count && i < CPOS_KBD_MAX_KEYS; ++i) {
        char c = (char)tolower(kb.keys[i]);
        if (!hasKey(kbPrev, c)) {
            onKey(c);
            if (c == ',' || c == '.' || c == '<' || c == '>') repKey = c, repAt = now + 400;
        } else if (c == repKey) {
            repHeld = true;
            if (now >= repAt) onKey(c), repAt = now + 90;
        }
    }
    if (!repHeld && repKey && !hasKey(kb, repKey)) repKey = 0;
}

// --- Arduino --------------------------------------------------------------------------------------------
void setup()
{
    prefsH = cpos_api->prefs.open("skypointer", 0);
    uint8_t ax = 0;
    size_t n = 1;
    if (prefsH >= 0 && cpos_api->prefs.get(prefsH, "axis", 0, &ax, &n) == 0 && n == 1) axisMap = ax % 8;
    if (prefGet32("lat", savedLat) && prefGet32("lon", savedLon) && (savedLat || savedLon)) {
        obsLat = savedLat * 1e-7;
        obsLon = savedLon * 1e-7;
        havePos = true;
    }

    scr = GFX.screen();
    cv = GFX.create(W, H, 16);
    if (!cv) cv = scr; // sin RAM para el lienzo: dibuja directo (con parpadeo)
    buildPalette();
    R = rotation();
    updateRenu();
    startCalibration();
    G.up = cpos_api->lora.gnss_begin(115200) == 0; // sin el Cap LoRa-1262 sigue sin GPS (hora por NTP)
}

void loop()
{
    handleKeys();
    readImu();
    pollGnss();
    updatePosition();
    tickTime();
    if (secTick && lastU && havePos) {
        secTick = false;
        double jd = jdNow();
        updateSky(jd);
    }

    static uint32_t lastDraw = 0;
    if (millis() - lastDraw >= 33) {
        lastDraw = millis();
        render();
    }
    cpos_api->delay_ms(1);
}
