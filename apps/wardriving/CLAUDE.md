# wardriving (0.2.x) — contexto
- SOLO PASIVO (`passive_only` en app.json): nunca transmite, anuncia, conecta, asocia ni autentica. BLE scan pasivo, LoRa solo RX en canal fijo, WiFi `unsupported` (la ABI 1.8 no tiene modo promiscuo). Perms: ble, wifi, lora, gnss, sd.
- `test/core_test.cpp` FALLA si el código llama algo que transmita: no relajar ese test. Cualquier feature nueva respeta la pasividad.
- Archivos: `wd_core.h` (lógica, testeada), `wd_ui.h` (UI testeada con stubs en `test/stub`), `main.cpp`. Reusa `../meshtastic/src/gnss.h` (include en app.json).
- Salida: CSV en /sdcard/wardriving/sessions, GeoJSON al cerrar. Brief de la ronda: `docs/briefs/BRIEF-wardriving-v3.md`.
