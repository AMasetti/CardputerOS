---
paths:
  - "sdk/include/**"
  - "sdk/libc_exports.def"
  - "os/components/cpos_core/api.c"
---
# ABI

- `sdk/include/cpos/abi.h` es la única fuente de verdad.
- Solo AGREGAR al final de cada tabla, usando slots `reserved[]`; subir `CPOS_ABI_MINOR`.
- Quitar o cambiar significado = major bump (rompe apps): requiere decisión explícita del usuario.
- Cambiar `libc_exports.def` => regenerar con `sdk/tools/gen_libc.py` y revisar `libc_fill.inc`.
- Subir `os/version.txt`. Correr el agente `abi-reviewer` sobre el diff antes de commitear.
