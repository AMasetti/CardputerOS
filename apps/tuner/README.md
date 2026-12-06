# Afinador

Afinador con el micrófono: nota en grande, medidor de cents, modo cromático y afinaciones de guitarra, bajo y ukelele.

## Permisos
- `audio_out`: tono de referencia
- `audio_in`: detección de frecuencia (YIN)

## Teclas
- `;` `.`: afinación anterior/siguiente
- `,` `/`: cuerda anterior/siguiente (fija la cuerda); Enter vuelve a automático
- Espacio: tono de referencia
- `-` `=`: A4 entre 430 y 450 Hz; `n` notación C D E / Do Re Mi

Salir al launcher: Fn + `` ` `` (lo maneja el OS).

## Recursos
Stack: 8192 bytes. Versión actual: 0.1.3 (ver `CHANGELOG.md`).

## Notas
Afinación, A4 y notación se guardan en la flash. El micrófono y el parlante no se abren a la vez.
