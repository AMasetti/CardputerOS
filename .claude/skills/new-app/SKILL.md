---
name: new-app
description: Crear una app nueva de CardputerOS con el esqueleto completo (app.json, CHANGELOG, README, src, test base, CLAUDE.md). Usar cuando el usuario pida "nueva app", "crear app X".
---
# /new-app <nombre> [permisos...]

1. Verificar que `apps/<nombre>` no exista. Nombre en kebab-case.
2. Copiar la estructura de la app más simple parecida (`apps/snake` o `apps/tuner`) como referencia; no copiar lógica.
3. Crear: `app.json` (version 0.1.0, perms mínimos, stack 8192), `CHANGELOG.md` ("0.1.0 — primera versión"), `README.md` (qué hace, permisos y por qué, teclas, RAM/stack, límites), `src/main.cpp`, `src/<nombre>_core.h` (lógica pura), `test/<nombre>_core_test.cpp` con línea `// RUN:`, `CLAUDE.md` (≤20 líneas).
4. `main.cpp` sigue `.claude/rules/ui-input.md` y `app-features.md`: teclas ;.,/ Enter ` Del, barra de teclas, versión con `APP_VERSION`.
5. Icono: dejar pendiente (`tools/gen_icons.py`) y avisarlo; no inventar un `icon.bin`.
6. Correr `.claude/scripts/run-host-tests.sh <nombre>` y `.claude/scripts/ui-audit.sh <nombre>`; informar resultados.
Delegar la implementación al agente `app-builder` si la app es más que un esqueleto.
