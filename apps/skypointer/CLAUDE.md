# skypointer (0.2.x) — contexto
- Buscador de cielo: estrellas, constelaciones, Sol, ISS (SGP4) y aéreos, con GPS + hora UTC + IMU (BMI270, sin magnetómetro: rumbo manual con `n`/Enter). Perms: imu, gnss, wifi, sd. Red: `cpos_api->netx.http_*` (HTTPS del OS, ABI 1.11): aviones de adsb.lol/airplanes.live/adsb.fi y TLE de Celestrak; libera el framebuffer mientras dura (`netBegin`/`netEnd`).
- NO leer enteros: `catalog.h` (generado por `tools/make_catalog.py`), `vendor/SGP4.c`. Usar grep.
- Archivos: `astro.cpp/h` (cálculo, verificado con `tools/verify_astro.py` y `tools/test_astro.cpp`), `sat.cpp/h` (TLE/ISS), `main.cpp`.
