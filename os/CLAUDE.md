# OS (firmware) — contexto

- Componentes: `cpos_hal` (display, teclado, SD, batería), `cpos_core` (loader, runner, api, net, ble, lora, audio, imu, gpio, intents), `cpos_ui` (launcher, store, ui, intents_ui).
- Loader propio (`loader.c`): código en RAM ejecutable, relocaciones `R_XTENSA_32`; apps linkeadas a 0x10000000/0x20000000 (`sdk/app.ld`).
- Todo lo que una app reserva por la ABI se libera al terminar (heap, FILE*, sockets, canvases, PWM, NVS, voces). Un servicio nuevo debe registrar y liberar por app.
- Salida: Fn+`` ` `` pone un flag; el siguiente llamado al OS hace `longjmp`. Si una app no llama al OS en 2 s, reinicia.
- Cambios: subir `os/version.txt`; ABI solo append (ver `.claude/rules/abi.md`); validar en QEMU (`CONFIG_CPOS_EMULATOR`) antes de hardware.
- No editar `sdkconfig` generado: tocar `sdkconfig.defaults` / `sdkconfig.qemu`.
- `font_data.c` (3k líneas) es generado por `tools/gen_fonts.py`; iconos por `tools/gen_icons.py`; no editar a mano.
- `idf.py` y `qemu-system-xtensa` no están instalados en este Mac: el build del OS y el emulador se validan en CI (`espressif/idf:v5.4.1`) o hay que instalarlos. El toolchain xtensa de apps sí está.
