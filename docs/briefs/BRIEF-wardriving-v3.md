# Brief v3: diagnóstico real de GNSS en wardriving

Todo lo anterior sigue vigente. Corregir exclusivamente `apps/wardriving` y no tocar OS, skypointer ni otros cambios del working tree.

## Problema observado en hardware

La app queda mostrando `GPS BUSCANDO 0 sat` y no permite saber si:

1. el puerto GNSS está abierto pero no llega ningún byte NMEA;
2. llegan sentencias NMEA pero el receptor aún no tiene fix;
3. hubo NMEA/fix y se perdió;
4. el OS está probando RX15 o RX13;
5. el usuario está bajo techo y necesita cielo abierto.

No asumir que `0 sat` significa el mismo fallo. La UI debe separar explícitamente esos estados.

## Implementación

- No tocar `os/components/cpos_core/lora.c`: el OS ya alterna RX15/RX13 cada 3 s dentro de `gnss_read()`.
- Consultar `cpos_api->lora.diag()` cuando `abi_minor >= 6` y mostrar su resultado truncado/normalizado. El diagnóstico del OS contiene `gps:sin datos`, `gps:datos`, `rx15` o `rx13`.
- Mantener `pollGnss()` activo siempre, incluso con la captura detenida.
- Agregar estados de GPS inequívocos:
  - `APAGADO`: usuario lo desactivó.
  - `ERROR`: `gnss_begin()` falló o el puerto no abre.
  - `NO NMEA`: puerto abierto, timeout configurable de 8 s sin ninguna sentencia válida; incluir `RX15/RX13` si está disponible.
  - `NMEA 0 SAT`: llegan sentencias NMEA válidas, pero GGA reporta 0 satélites/fix; esto puede ser normal bajo techo.
  - `SIN FIX`: hubo NMEA/fix antes, pero se perdió.
  - `FIX`: posición fresca; mostrar satélites, HDOP y edad.
- No llamar `gnss_write`, no modificar baud ni transmitir al receptor.
- Mostrar en dashboard una versión corta: `GPS NMEA 0 SAT`, `GPS NO NMEA`, `GPS FIX 8 sat`.
- En diagnóstico mostrar: `GNSS puerto abierto/cerrado`, `NMEA SI/NO`, `RX15/RX13`, `sats`, `hdop`, edad y motivo.
- Agregar mensaje de ayuda: `NMEA 0 SAT: salir al exterior; NO NMEA: revisar hat/cableado.` No prometer fix indoors.
- Si el OS `diag` no está disponible por ABI anterior, mantener fallback con `NMEA SI/NO` y no romper el build.

## Tests

- Extender tests UI/host para todas las combinaciones: puerto cerrado, sin NMEA, NMEA válido con 0 satélites, NMEA con fix, fix perdido y diagnóstico RX13/RX15.
- Mantener los tests de pasividad y layout.
- `python3 sdk/tools/build_app.py apps/wardriving` y `readelf -l`.
- Bump versión a `0.2.1` en `app.json`, `CHANGELOG.md` y README.
- No commitear, pushear ni flashear en esta sesión.
