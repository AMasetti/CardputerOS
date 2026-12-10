# Changelog — Wardriving pasivo

## 0.2.2
- Barra superior sigue System > Appearance; capturando sigue en rojo (indicador de grabación). Requiere OS 0.12.0.

## 0.2.1
- Diagnóstico de GPS real. Antes quedaba en "GPS BUSCANDO 0 sat" sin decir por qué; ahora cada caso tiene
  su estado:
  - `APAGADO`: apagado con G.
  - `ERROR`: `gnss_begin()` falló o el puerto no abre.
  - `ESPERANDO`: puerto abierto hace menos de 8 s, todavía sin NMEA.
  - `NO NMEA`: 8 s sin ninguna sentencia NMEA válida (nunca llegó o se cortó), con el pin RX15/RX13 que
    está probando el OS.
  - `NMEA 0 SAT` (o `NMEA n SAT`): llegan sentencias válidas pero sin fix. Bajo techo es normal.
  - `SIN FIX`: había fix y se perdió.
  - `FIX`: posición fresca, con satélites y precisión.
- Diagnóstico (H H): puerto GNSS abierto/cerrado, `NMEA SI/NO`, lo que ve el OS (`lora.diag()`,
  ABI minor ≥ 6: `OS datos/sin datos` y `RX15/RX13`), satélites, edad del fix, HDOP y motivo
  (`revisar hat/cableado`, `bytes sin NMEA valido`, `NMEA se corto`, `0 sat: salir al exterior`...).
  Con un OS sin `diag` dice `OS sin diag` y usa solo lo que ve la app.
- Ayuda: `NMEA 0 SAT: salir al exterior; NO NMEA: revisar hat/cableado.`
- No se escribe al receptor ni se cambia el baud: el OS sigue alternando RX15/RX13 dentro de `gnss_read()`,
  que la app llama siempre, también con la captura detenida.

## 0.2.0
- Pantalla nueva: la anterior era ilegible en el hardware, con todo apretado en una línea. Ahora hay un
  dashboard con filas separadas, estados en texto y color con significado fijo (como BLE Sentinel):
  - el encabezado dice `CAPTURA ACTIVA` (rojo), `PAUSADA` (amarillo) o `DETENIDA` (gris), con el tiempo
    capturado en la sesión;
  - `Sesion XXXX` y `SD: GRABANDO` (verde), `RAM` (amarillo), `ERROR` (rojo) o `SIN SESION`;
  - BLE y LoRa: `ESCUCHANDO`, `APAGADO` o `ERROR`, con `ids` (identidades) y `ev` (eventos de la sesión);
    en pausa, las radios activadas dicen `listo`;
  - WiFi: `NO DISP` (`ABI 1.8`);
  - GPS: `FIX` (solo con un fix fresco), `BUSCANDO`, `SIN FIX`, `APAGADO` o `ERROR`;
  - la última actividad, las muestras, el lote pendiente y los controles, en dos líneas.
- Ayuda (`H` o `?`) con una acción por línea. `H` otra vez abre el diagnóstico: BLE pasivo, WiFi no
  disponible y su motivo, canal LoRa, GPS (puerto, NMEA, fix, satélites, edad), SD y su motivo,
  archivo de sesión y versión. `H` vuelve al dashboard. `esc` vuelve directo y `w` abre el diagnóstico.
- Los avisos de cada tecla se ven 2,5 s en lugar de "Ultimo:".
- Sin cambios en la captura, el formato de archivos ni la lógica pasiva.

## 0.1.0
- Primera versión. Solo escucha: no transmite, no anuncia, no conecta ni se asocia en ninguna radio.
- BLE: scan pasivo con identidad estable (fingerprint de BLE Sentinel; la MAC es un dato efímero).
  Guarda RSSI mín/máx/promedio, primera/última vez, nombre y categoría por identidad (hasta 48).
- LoRa: solo recepción en 915.000 MHz, SF9, BW125, sync 0x12, a la vista en pantalla. RSSI, SNR,
  frecuencia y payload en hex truncado, sin interpretar (hasta 32 identidades).
- WiFi: `unsupported`. La ABI 1.8 solo tiene un scan STA activo (manda probe requests) y sin BSSID. El
  README documenta la extensión de ABI necesaria. La app apaga el WiFi del OS mientras corre.
- GPS del Cap LoRa-1262 (`gnss.h` de Meshtastic): las muestras sin fix van marcadas con `gps_valid=false`.
- Sesiones en `/sdcard/wardriving/sessions`: CSV `.part` append-only por lotes (5 s o 32 filas) que
  pasa a `.csv` al cerrar, más GeoJSON y JSON de metadatos. Al arrancar, recupera los `.part` que
  quedaron sin cerrar. Nunca borra nada.
