# meshtastic (0.2.x) — contexto
- Nodo Meshtastic 2.x completo: chat, DMs, nodos, posición, retransmisión. Región ANZ 915-928 MHz, LongFast. Perms: lora, gnss, wifi, sd, audio_out. Stack 10240.
- Archivos: `mesh_core.h` (protocolo/cripto, testeado), `mqtt_core.h`, `phone_api.h`, `gnss.h` (reutilizado por wardriving y compass), `settings.h`, `main.cpp` (UI, 1.3k líneas: leer por tramos).
- Tests: `test/mesh_test.cpp` (requiere openssl, el RUN lo resuelve con brew), `crosscheck.py`, `phone_test.py`.
- Teclas: Tab cambia Chat/Nodos/Config; Fn+;.,/ flechas (hay texto, ver rules/ui-input.md excepción).
- No romper el formato de nodos en SD: lo lee compass.
