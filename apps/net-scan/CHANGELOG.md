# Changelog — Net Scan

## 0.1.3
- La revisión de puertos ya no deja la pantalla colgada: avanza de a 5 puertos con progreso, se frena con Esc y, si un equipo no contesta a dos tandas seguidas (descarta los paquetes), corta sola y lo dice ("No answer from 10 ports: filtered") en vez de esperar todos los timeouts.

## 0.1.2
- Barra superior y colores siguen System > Appearance (tema y color de acento del OS). Requiere OS 0.12.0. Toda la paleta sigue el tema.

## 0.1.1
- Teclas unificadas: Esc (`) es el único atrás; Del ya no vuelve.

## [0.1.0]
- Primera versión: redes WiFi en el aire (detalle completo + gráfico de canales), datos de la red conectada, barrido ARP de la subred con fabricante por MAC, ping, puertos, nombre NetBIOS y banner HTTP por host, informe en /netscan. Requiere OS 0.11.0 (ABI 1.9).
