---
paths:
  - "os/**"
---
# OS

- C (ESP-IDF 5.4). Un servicio que reserva recursos por app debe registrarlos para liberarlos al terminar la app.
- Subir `os/version.txt` en todo cambio de OS (la store ofrece la actualización).
- No editar `os/sdkconfig`, `os/build/**`, `font_data.c` (generado): usar `sdkconfig.defaults`/`sdkconfig.qemu`, `tools/gen_*.py`.
- Probar UI/loader en QEMU (`CONFIG_CPOS_EMULATOR`) antes de hardware; decir explícitamente qué no se pudo probar.
- Nada de bloqueos largos en el hilo de UI; el teclado se sondea por I2C.
