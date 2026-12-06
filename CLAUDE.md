# CardputerOS

OS (ESP-IDF 5.4, ESP32-S3) + SDK + apps ELF para M5Stack Cardputer. Las apps se cargan en RAM desde la SD.
El OS es dueño de todo el hardware; las apps solo hablan con la ABI.

## Mapa
- `os/` firmware (`components/cpos_core|cpos_hal|cpos_ui`), versión en `os/version.txt`
- `sdk/include/cpos/abi.h` fuente única de la ABI; `sdk/shim/` shims Arduino/M5Cardputer; `sdk/tools/build_app.py`
- `apps/<name>/` `app.json` + `CHANGELOG.md` + `src/` (+ `test/`, `CLAUDE.md` en apps con lógica propia)
- `docs/architecture.md` (cómo está construido), `docs/intents.md` (generado), `docs/briefs/` (briefs viejos)

## Comandos
- Todo (apps + host tests): `.claude/scripts/check-all.sh`
- Host tests: `.claude/scripts/run-host-tests.sh [app]`
- Auditoría de teclas/UI: `.claude/scripts/ui-audit.sh [app]`
- App: `python3 sdk/tools/build_app.py apps/<name>` (toolchain xtensa en ~/.espressif: sí está; `check-all.sh` compila las 19)
- OS: `cd os && idf.py build` (idf.py NO está instalado en este Mac: lo compila CI)

## Reglas duras (detalle en `.claude/rules/`, se cargan por ruta)
1. Cambio en `apps/X/src` => subir `version` en `app.json` + línea en `CHANGELOG.md` (el push a master publica).
2. Cambio en `os/` o `sdk/` => subir `os/version.txt`; `abi.h` solo se agrega al final y sube `CPOS_ABI_MINOR`.
3. Teclas uniformes: `;` `.` `,` `/` navegan, Enter elige, `` ` `` vuelve, Fn+`` ` `` sale (lo maneja el OS). Ver `ui-input.md`.
4. Lógica pura en `*_core.h` sin dependencias del OS, con host test.
5. Sin atribución de IA: ni Co-Authored-By, ni trailer `Claude-Session:`/URLs de sesión, ni "Generated with", en commits/PRs/issues/releases (`rules/attribution.md`; hook lo bloquea). Autor siempre AMasetti.
6. No leer enteros: `catalog.h`, `SGP4.c`, `font_data.c`, `world_ir_codes.h`, `build/` (usar grep).

## Contexto y handoff
Estado por área en `docs/briefs/` y `STATE.md` si existe. Con contexto grande: `/compact` o sesión nueva.
Subagentes en `.claude/agents/` (app-builder, os-builder, host-tester, ui-consistency-auditor, abi-reviewer, emu-validator, release-checker).
