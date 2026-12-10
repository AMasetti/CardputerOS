# WiZ RC

Control remoto por WiFi (UDP 38899, sin autenticación) para lámparas WiZ en la misma red: encendido, color, blanco, brillo y escenas.

## Permisos
- `wifi`: hablar con las lámparas por UDP

## Teclas
- Red WiFi: `;` `.` elegir, Enter conectar, `r` buscar
- Clave/IP: escribir, Enter aceptar, Del borrar, Esc (`` ` ``) cancelar
- Lámparas: Enter controlar, `r` buscar, `i` agregar por IP, `w` cambiar de red
- Control: Tab modo (color/blanco/escena), Espacio prender/apagar, `;` `.` campo, `,` `/` valor, `1`–`8` colores, Esc (`` ` ``) volver

Salir al launcher: Fn + `` ` `` (lo maneja el OS).

## Recursos
Stack: 8192 bytes. Versión actual: 0.1.3 (ver `CHANGELOG.md`).

## Notas
Las lámparas WiZ no usan autenticación: cualquiera en la red puede controlarlas.
