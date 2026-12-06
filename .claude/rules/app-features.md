---
paths:
  - "apps/**"
---
# Características obligatorias de toda app

1. `icon.bin` + `icon.png` y `displayName`/`description` en `app.json`.
2. `README.md` corto: qué hace, permisos, teclas, RAM/stack, límites conocidos.
3. Versión visible (pantalla "acerca de", título o pie) y coincidente con `app.json`.
4. Salida limpia: cerrar archivos/sockets/ble que abrió; no depender de que el OS los libere.
5. Errores sin crash: SD ausente, GPS sin fix, WiFi caído se muestran en pantalla.
6. Intents declarados en `app.json` si expone funciones (regenerar `docs/intents.md` con `tools/gen_intents_doc.py`).
7. Permisos: el README lista por qué se pide cada uno.
8. Apps pasivas (`passive_only`) no transmiten, anuncian ni conectan.
