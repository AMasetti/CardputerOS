# Buscador de cielo (skypointer)

Sostenés el Cardputer-Adv como una cámara y la pantalla es una ventana al cielo: sobre lo que estás
apuntando se dibujan estrellas, constelaciones, el Sol, la ISS y el tráfico aéreo, en su posición real.
La posición se calcula con el GPS, la hora UTC y la actitud del equipo (el BMI270).

## Cómo se usa

1. Con el Cap LoRa-1262 espera el fix del GPS (también da la hora). Sin GPS, la hora se pone con `s`
   (NTP por WiFi) y la posición es la última que se guardó con fix. Si no hay hora o no hay posición,
   no dibuja nada y lo dice en pantalla.
2. Dejalo quieto sobre la mesa mientras calibra el giróscopo.
3. Fijá el rumbo (el BMI270 tiene 6 ejes: no hay magnetómetro, el norte no se conoce solo):
   - `n`: apuntá el borde de arriba al norte (o, si lo tenés parado, la parte de atrás) y apretá. Queda
     con un error de unos 3°.
   - `enter`: apuntá el equipo a la referencia que propone la app (el Sol si está a más de 10°; si no, la
     estrella más brillante sobre 20°, marcada con un círculo verde, o con una flecha en el borde si
     está fuera de pantalla) y apretá. Es lo más preciso: se mide contra la altura real.
   - `,` y `.`: mueven el cielo 1° a la izquierda o a la derecha (si las dejás apretadas se repiten).
4. El rumbo deriva de a poco con el giróscopo: abajo a la derecha dice el error estimado (`rumbo ±N°`,
   verde, amarillo o rojo). Cuando se pone feo, volvé a fijarlo. La inclinación no deriva.

## Teclas

| Tecla | Qué hace |
|-------|----------|
| `tab` | Capa: Estrellas · Satélites · Aéreos · Todo |
| `n` | Fijar el norte con el borde de arriba |
| `enter` | Fijar el rumbo apuntando a la referencia propuesta |
| `,` `.` | Mover el cielo 1° a la izquierda / derecha |
| `s` | Sincronizar por WiFi: hora (NTP), TLE de la ISS y aviones cercanos |
| `a` | Bajar los aviones cercanos por WiFi (según la posición del GPS) |
| `c` | Recalibrar el giróscopo (dejalo quieto) |
| `x` | Cambiar la orientación del sensor si los ejes no coinciden (se guarda) |

Las capas eligen qué objetos se dibujan; el horizonte (0°), las marcas cada 30° de azimut, la cruz
central, el Sol y el HUD (azimut y altura de adonde apuntás, hora UTC, satélites GPS, capa y rumbo)
están siempre. Las estrellas bajo el horizonte se ven apagadas.

## De dónde salen los datos

- **Estrellas y constelaciones**: `src/catalog.h`, generado por `tools/make_catalog.py` con HYG
  Database v4.1 (astronexus, CC BY-SA 4.0) y las líneas de d3-celestial (ofrohn, BSD). 2093 estrellas
  y 743 segmentos.
- **Sol y paso a horizonte**: `src/astro.cpp` (Meeus abreviado, precesión IAU 1976, refracción de
  Bennett). **Satélites**: SGP4 de Vallado portado a C por aholinch (dominio público), en
  `src/vendor`. Todo se verifica contra PyEphem con `python3 tools/verify_astro.py` (hace falta
  `pip install ephem`).
- **Posición y hora**: GNSS del Cap LoRa-1262 (el mismo lector NMEA que las apps de Meshtastic), o la
  última posición guardada en la flash y la hora por NTP.
- **TLE de la ISS**: por HTTPS desde `celestrak.org` (`gp.php?CATNR=25544&FORMAT=TLE`) y, si no contesta,
  desde `api.wheretheiss.at`. Se guarda en la flash y en `/sdcard/skypointer/tle.txt`, y solo se vuelve a
  bajar si tiene más de 7 días. La red es la que guardaste en System > WiFi del OS (permiso `wifi`). Con el
  TLE, la ISS se dibuja con su traza de 10 minutos; si cae fuera de la pantalla aparece una flecha en el
  borde, y el HUD dice su azimut y altura (o "bajo el horizonte").
- **Tráfico aéreo**: lista pública de ADS-B alrededor de tu posición del GPS (60 millas náuticas), por HTTPS y
  sin clave: `api.adsb.lol`, y si no contesta `api.airplanes.live` y `opendata.adsb.fi`. Se baja con `a`
  (o con `s`, junto con la hora y el TLE). Cada avión es un triángulo orientado por su rumbo, con el vuelo y la
  altitud en pies; se conservan los 20 más cercanos. Entre dos descargas se mueven según su rumbo y velocidad
  (hasta 10 minutos), y el HUD dice cuántos hay y de hace cuánto son. No usa archivos de la SD.
- **Red**: necesita CardputerOS 0.13.0 (cliente HTTPS del OS, ABI 1.11). Mientras baja datos libera el
  framebuffer para que entren el WiFi y TLS: la pantalla muestra solo una franja con el avance.

## Qué falta

- Aéreos: es una foto cada vez que apretás `a`; no se actualiza sola.
- Luna y planetas (falta un modelo verificado; queda para 0.2.0).
- Posición manual: sin GPS hace falta haber tenido un fix alguna vez.
- Rumbo absoluto sin magnetómetro: hay que fijarlo a mano y se corre con el tiempo.

## Licencias

- SGP4: dominio público (`third_party/LICENSE-sgp4.txt`).
- HYG Database: CC BY-SA 4.0 (`third_party/LICENSE-hyg.txt`); el catálogo derivado conserva esa licencia.
- d3-celestial: BSD (`third_party/LICENSE-d3celestial.txt`).
