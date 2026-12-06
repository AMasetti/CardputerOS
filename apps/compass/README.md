# Brújula

Brújula con acelerómetro y giróscopo (BMI270 no tiene magnetómetro): vista 3D, vista 2D con nivel y, con el Cap LoRa-1262, GPS y vista Destino.

## Permisos
- `imu`: orientación
- `gnss`: velocidad/altitud/satélites y destinos (opcional)
- `sd`: puntos en /compass/points.csv

## Teclas
- Tab / `m`: vista 3D / 2D / Destino
- Enter: fijar el norte hacia donde apunta
- `,` `/`: girar el norte 5°
- `;` `.`: destino anterior/siguiente
- `p` guardar posición, Del borrar punto, `c` recalibrar giróscopo, `x` cambiar orientación del sensor

Salir al launcher: Fn + `` ` `` (lo maneja el OS).

## Recursos
Stack: 8192 bytes. Versión actual: 0.2.1 (ver `CHANGELOG.md`).

## Notas
El rumbo deriva con el tiempo: volver a fijar el norte de vez en cuando. Sin GPS, es solo brújula.
