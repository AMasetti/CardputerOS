# Net Scan

Escáner de redes para el Cardputer. Tres pestañas (`,` `/` para cambiar):

- **WiFi**: todos los puntos de acceso al alcance (hasta 32), del más fuerte al más débil. Enter abre el detalle:
  SSID, **BSSID y fabricante**, canal y frecuencia, señal en dBm y %, **seguridad** (Open/WEP/WPA/WPA2/WPA3…, marcada
  en color si es débil o abierta), cifrados (pairwise/group), modos **802.11 b/g/n/LR**, WPS y país. `c` muestra un
  gráfico de congestión por canal (1-13). `*` marca el AP al que estás conectado.
- **Net**: la red a la que estás conectado: los datos del AP, tu IP/máscara/MAC/nombre, **gateway** (con MAC y
  fabricante), DNS, broadcast y el rango que se va a escanear.
- **Hosts**: barrido **ARP** de tu subred (2 pasadas): IP, MAC, fabricante y ping de cada dispositivo. Enter abre el
  detalle y `p` revisa 16 puertos comunes de ese host, pide su **nombre NetBIOS** y lee el **banner HTTP**
  (servidor y título de la página). Las MAC privadas/aleatorias (teléfonos) se marcan.

`s` guarda un informe de todo en `/netscan/<red>.txt` en la SD. `r` vuelve a escanear.

> Usalo en redes tuyas o con permiso. El barrido es ARP, lo mismo que hace cualquier teléfono al unirse; los puertos se
> revisan solo en el host que elegís, nunca en masa.

## Teclas
`, /` pestaña · `; .` mover · Enter abrir/conectar · Esc (`` ` ``) volver · `r` escanear · `c` canales · `p` puertos (host; Esc lo frena, y si el equipo no contesta corta solo) · `s` informe

## Permisos
- `wifi`: escanear redes, conectar a la red guardada (System > WiFi), ARP, ping y puertos.
- `sd`: informe y la tabla de fabricantes, que viaja dentro del propio `.elf` (~540 KB, se lee desde la tarjeta sin usar RAM).

## Requisitos, RAM y límites
- OS **0.11.0** (ABI 1.9). Stack 8 KB; ~65 KB de lienzo + ~35 KB de código, datos y listas (96 hosts, 32 APs).
- Redes mayores a /24: escanea el /24 donde estás; redes /31 o más chicas no se escanean.
- Tabla de fabricantes: registro IEEE (vía nmap-mac-prefixes, `tools/gen_oui.py`); los bloques vendidos en trozos chicos no
  figuran y se muestran como "unknown maker".
- ICMP bloqueado = el host aparece sin ping. HTTPS no se lee (sin TLS en las apps).
