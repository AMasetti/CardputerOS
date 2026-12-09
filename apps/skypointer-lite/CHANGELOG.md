# Changelog — Buscador de cielo lite

## [0.1.1]
- Corrige "not enough memory": pedía el framebuffer del OS (64,8 KB) además de su propio lienzo, 130 KB juntos. Ahora solo el lienzo y empuja directo al panel.

## [0.1.0]
- Primera versión: copia recortada de skypointer 0.1.2 con sólo estrellas, Sol, GPS e IMU.
- Eliminados del código: SGP4/TLE/ISS, tráfico aéreo (JSON), líneas de constelaciones, WiFi/HTTP/DNS/NTP
  y las preferencias de TLE. Catálogo lite sin `SkySeg`.
