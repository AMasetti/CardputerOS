# compass (0.2.x) — contexto
- Brújula sin magnetómetro: norte fijado a mano (Enter) + giroscopio BMI270, filtro Mahony para inclinación. Rumbo deriva: es esperado.
- Perms: imu, gnss, sd. GPS opcional: si no llega NMEA en los primeros segundos apaga el UART y oculta la vista Destino.
- Archivos: `src/main.cpp` (UI/vistas), `src/nav.h` (lógica pura: rumbo/distancia, testeada).
- Test: `.claude/scripts/run-host-tests.sh compass` (`test/nav_test.cpp`).
- Destinos: puntos guardados en SD y nodos de meshtastic con posición (formato compartido con apps/meshtastic).
