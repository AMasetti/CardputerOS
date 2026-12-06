# Apps — contexto común

- Una app = `app.json` (name, displayName, version, description, perms, stack, intents) + `CHANGELOG.md` + `src/` + `icon.bin/png`.
- Código tipo Arduino/M5Cardputer; hardware solo vía headers del SDK (`sdk/shim`). Sin `std::string` ni libs nuevas salvo necesidad real.
- Permisos mínimos (`audio_out audio_in sd wifi ble imu gnss lora ir gpio`). Stack explícito.
- Sale con Fn+`` ` `` (OS). La app no debe capturarlo.
- Lógica sin OS en `*_core.h` + host test en `test/` (ver `.claude/rules/tests.md`).
- Teclas y características obligatorias: `.claude/rules/ui-input.md` y `app-features.md`.
- Antes de cerrar: `.claude/scripts/run-host-tests.sh <app>` y `.claude/scripts/ui-audit.sh <app>`.
