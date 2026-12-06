# BRIEF-v4 — compilar una versión mínima estable de Skypointer

Objetivo de esta ronda: producir un ELF nuevo que cargue en el Cardputer. No destruir la app completa.
Crear una variante nueva `apps/skypointer-lite/` con nombre `skypointer-lite`, versión `0.1.0`,
README y CHANGELOG propios. Copiar sólo lo necesario y modificar el código de la variante.

## Qué debe conservar

- pantalla de apuntado;
- estrellas del catálogo y su posición;
- Sol;
- GPS/GNSS para ubicación y hora;
- IMU/actitud;
- calibración de rumbo y salida normal con Fn+`;
- permisos mínimos necesarios: imu y gnss; agregar sd sólo si realmente se usa para la app mínima.

## Qué debe eliminar de la variante lite

Eliminar del código compilado, no sólo ocultar en pantalla:

- tráfico aéreo y `Aircraft`/JSON;
- SGP4, TLE, ISS y `sat.cpp`/vendor SGP4;
- líneas de constelaciones (`SkySeg`, `SKY_SEGS` y el dibujo de segmentos);
- WiFi, HTTP, DNS, NTP y toda descarga de red;
- preferencias relacionadas con TLE, aircraft o red;
- cualquier tabla o función que quede sin usar.

La variante puede usar el catálogo de estrellas compacto, pero conservar sólo estrellas; si el catálogo
actual contiene segmentos, generar un catálogo lite sólo con `SkyStar` y el array de estrellas.
No usar `std::string` ni agregar librerías.

## Diseño de implementación

Preferir una copia pequeña y explícita de `main.cpp`/`astro.cpp` antes que #ifdefs frágiles. El resultado
debe seguir la ABI existente y compilar con `python3 sdk/tools/build_app.py apps/skypointer-lite`.
No cambiar `apps/skypointer/`.

Usar permisos y stack explícitos en `app.json`. No tocar el loader ni el OS en esta ronda salvo que
el build revele un error real de ABI.

## Criterios de aceptación obligatorios

1. `python3 sdk/tools/build_app.py apps/skypointer-lite` termina bien y produce
   `dist/skypointer-lite-v0.1.0.elf`.
2. `xtensa-esp32s3-elf-readelf -lW` muestra los dos PT_LOAD; reportar `code p_memsz` y `data p_memsz`.
3. La variante lite debe tener al menos 20 KB menos de código que Skypointer 0.1.2; objetivo: menos de
   45 KB de código y menos de 12 KB de datos.
4. `python3 sdk/tools/build_app.py apps/skypointer` sigue produciendo su ELF sin cambios.
5. `idf.py build` del OS termina bien si el OS quedó modificado por la instrumentación; no cambiar OS
   salvo necesidad.
6. No commit, no push, no flash, no monitor serie.

Al terminar, resumir archivos, tamaños exactos de ambos ELF y comandos ejecutados. Dejar el working tree
listo para que el usuario copie el ELF de lite a la SD y lo pruebe.
