# Buscador de cielo lite

Variante mínima de `skypointer` pensada para entrar en la RAM ejecutable del OS. Muestra las estrellas
del catálogo (1355, mag ≤ 4,2 más las con nombre) y el Sol en su posición real, según el GPS (posición y
hora UTC) y la actitud del IMU. No tiene satélites/ISS, tráfico aéreo, líneas de constelaciones ni red.

Teclas: `n` fija el norte, `enter` fija el rumbo en el Sol o una estrella, `,` `.` mueven el cielo 1°,
`c` recalibra el giróscopo, `x` cambia la orientación del sensor. Salida normal con Fn+`.
Permisos: `imu`, `gnss`. La hora sólo viene del GPS (no hay NTP).

Compilar: `python3 sdk/tools/build_app.py apps/skypointer-lite`. Licencias en `third_party/`.
