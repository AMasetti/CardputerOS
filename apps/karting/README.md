# Karting

Telemetría de karting sin GPS con el Cardputer en el bolsillo: estima el recorrido con el IMU y detecta las vueltas por repetición del circuito.

## Permisos
- `audio_out`: pitidos de arranque/vuelta/final
- `imu`: estimación de recorrido
- `sd`: sesiones en /karting (archivos nuevos, nunca borra)

## Teclas
- Configuración: `;` `.` vueltas, `r` vuelta de reconocimiento, Enter seguir
- G0 quieto: calibra gravedad y giróscopo (2 s)
- Fin de sesión: G0 5 s o Enter 3 s
- Resultados: Tab cambia vueltas / trazado / datos

Salir al launcher: Fn + `` ` `` (lo maneja el OS).

## Recursos
Stack: 8192 bytes. Versión actual: 0.1.3 (ver `CHANGELOG.md`).

## Notas
La carrera arranca sola al acelerar; una parada brusca no termina la sesión.
