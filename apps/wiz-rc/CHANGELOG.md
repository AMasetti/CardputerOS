# Changelog — WiZ RC

## 0.1.5
- Barra superior y colores siguen System > Appearance (tema y color de acento del OS). Requiere OS 0.12.0. Fondo, texto y selección también.

## 0.1.4
- Teclas unificadas: Esc (`) vuelve y cancela la entrada de texto (antes Del, w o Tab); Del solo borra; listas con wrap.

## 0.1.3
- Intents (CardputerOS 0.7.0 and later, docs/intents.md): light.on, light.off, light.brightness, light.color, light.temp, light.scene, light.find.

## 0.1.2
- New vector launcher icon (CardputerOS 0.6.0 and later; 0.5.0 icons were bitmaps).

## 0.1.1
- Launcher icon (shown by CardputerOS 0.5.0 and later).

## [0.1.0]
- Control de luces WiZ por UDP (puerto 38899), sin nube ni app: solo hace falta estar en la misma red WiFi.
- Elige la red WiFi, escribe la clave con el teclado y la recuerda.
- Busca las lámparas por broadcast, o se agrega una a mano por IP (`i`). Se controla una lámpara o todas juntas.
- Modo Color (tono, saturación y brillo, atajos `1`-`8`), modo Blanco (temperatura 2200–6500 K y brillo) y modo Escena (las 32 escenas de WiZ).
- `space` prende y apaga. Los valores se mantienen y aceleran al dejar apretado `,` `/`.
