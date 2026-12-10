# BLE Sentinel

Detector pasivo de dispositivos BLE por firma de manufacturer data: drones (ASTM Remote ID), smart glasses, trackers y más. Solo escucha; nunca transmite ni conecta.

## Permisos
- `audio_out`: alertas sonoras por categoría
- `sd`: log de avistamientos y export CSV/JSON (opt-in)
- `ble`: scan pasivo

## Teclas
- G0 mantenido ~0,8 s: activar/silenciar alertas (arranca en mute)
- G0 corto en Seguimiento: tono de búsqueda
- Espacio: pausar/reanudar el scan
- `;` `w` / `.` `s`: mover la selección (con el scan pausado)
- Enter: lista → detalle → seguimiento
- Esc (`` ` ``): un paso atrás
- `c` nuevo contexto, `e` exportar a SD, `l` log continuo, `r` reiniciar sesión, `+`/`-` volumen

Salir al launcher: Fn + `` ` `` (lo maneja el OS).

## Recursos
Stack: 8192 bytes. Versión actual: 0.11.3 (ver `CHANGELOG.md`).

## Notas
Fingerprint resistente a rotación de MAC. Sin RTC: los timestamps son relativos al arranque.
