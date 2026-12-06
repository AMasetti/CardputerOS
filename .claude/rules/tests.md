---
paths:
  - "**/test/**"
  - "**/tests/**"
  - "**/*_core.h"
---
# Tests

- Host tests con `c++ -std=c++17` (sin hardware). Primera línea del archivo: `// RUN: <comando>` con rutas relativas a la raíz del repo y binario en `$OUT` (lo reemplaza el runner). Ej.:
  `// RUN: c++ -std=c++17 -Iapps/compass/src apps/compass/test/nav_test.cpp -o $OUT && $OUT`
- La lógica pura vive en `*_core.h` sin includes del OS; lo que toca ABI se stubea en `test/stub/`.
- Cada bug arreglado deja un test de regresión. Un test que falla se informa tal cual, no se silencia.
- Los tests no escriben fuera de `$TMPDIR`/`$OUT`.
- Runner: `.claude/scripts/run-host-tests.sh [app]`.
