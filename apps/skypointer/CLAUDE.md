# skypointer (0.1.x) — contexto
- Buscador de cielo: estrellas, constelaciones, Sol, ISS (SGP4) y aéreos, con GPS + hora UTC + IMU (BMI270, sin magnetómetro: rumbo manual con `n`/Enter). Perms: imu, gnss, wifi, sd.
- NO leer enteros: `catalog.h` (generado por `tools/make_catalog.py`), `vendor/SGP4.c`. Usar grep.
- Archivos: `astro.cpp/h` (cálculo, verificado con `tools/verify_astro.py` y `tools/test_astro.cpp`), `sat.cpp/h` (TLE/ISS), `main.cpp`.
- Variante mínima: `apps/skypointer-lite` (sin red/SGP4/constelaciones). No cambiar una al tocar la otra sin avisar; ver `docs/briefs/BRIEF-v4.md`.
