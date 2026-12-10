# net-scan (0.1.x) — contexto
- Escáner WiFi/LAN. Necesita ABI 1.9 (`cpos_api->netx`: scan_info, info, arp_request/lookup, ping, tcp_scan, tcp_banner; implementado en `os/components/cpos_core/net.c`).
- `src/netscan_core.h`: lógica pura (textos de auth/cifrado, rango de barrido, búsqueda de fabricante, NetBIOS, banner HTTP); test en `test/netscan_core_test.cpp`.
- `data/oui.bin`: tabla de fabricantes por MAC, generada por `tools/gen_oui.py` (registro IEEE vía nmap-mac-prefixes). Viaja al final del propio .elf (`"blob"` en app.json: `[datos][u32 len]["CPBL"]`) y la app la lee por búsqueda binaria desde la SD (/apps/net-scan-*.elf): no usa RAM. No leerla entera.
- Barrido = solo ARP (2 pasadas, lotes de 6: la tabla ARP de lwip guarda ~10 entradas). Puertos/NetBIOS/banner solo del host elegido (`p`), nunca masivo.
- Teclas: `, /` pestaña, `; .` mover, Enter abrir/conectar, `` ` `` (Esc) volver, `r` reescanear, `c` canales, `p` puertos, `s` informe.
- Sin emulador para esto: net.c tiene respuestas falsas bajo CONFIG_CPOS_EMULATOR; lo real se prueba en la placa.
