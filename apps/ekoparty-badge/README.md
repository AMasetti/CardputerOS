# Ekoparty 22 Badge

Badge de la Ekoparty 22: muestra el logo y un QR a AMasetti.com.

## Permisos
- Ninguno.

## Teclas
- Cualquier tecla alterna entre logo + QR y QR a pantalla completa

Salir al launcher: Fn + `` ` `` (lo maneja el OS).

## Recursos
Stack: 8192 bytes. Versión actual: 0.1.4 (ver `CHANGELOG.md`).

## Notas
El logo vive en `src/logo.h` (16 colores, 4 bpp); regenerar con `python3 tools/img2h.py assets/ekoparty22.jpg src/logo.h --size 130 --colors 16`.
