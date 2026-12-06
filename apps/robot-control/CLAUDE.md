# robot-control (0.1.x) — contexto
- Control remoto único: Sphero BB-8/Ollie (v1), R2-D2/BOLT (v2), Parrot Rolling Spider (BLE), Jumping Sumo (WiFi). Perms: ble, wifi.
- Un driver por familia: `drv_sphero1|sphero2|mini|sumo.cpp` sobre `*_core.h` (protocolo puro, testeado). `robot.h` es la interfaz común.
- Tests: `test/{sphero1,sphero2,minidrone}_test.cpp` corren con el runner; `sumo_test.cpp` necesita `run_sumo_test.py` (drone falso por sockets), no corre en el runner.
- Hardware real necesario para validar el apareamiento; los host tests solo cubren paquetes.
