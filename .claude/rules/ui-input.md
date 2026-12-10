---
paths:
  - "apps/**"
  - "os/components/cpos_ui/**"
---
# Teclas y navegación (convención única)

| Tecla | Acción |
|---|---|
| `;` | arriba / valor anterior |
| `.` | abajo / valor siguiente |
| `,` | izquierda / disminuir / pestaña anterior |
| `/` | derecha / aumentar / pestaña siguiente |
| Enter | seleccionar / confirmar |
| `` ` `` (la tecla **Esc**) | volver un nivel / cancelar (en la raíz de la app: nada). Única tecla de "atrás" |
| Tab | siguiente sección/pestaña/vista (alias de `/` entre secciones) |
| Space | acción secundaria (pausa, on/off) |
| Del | borrar texto o el elemento elegido (con confirmación). **Nunca** es "volver" |
| Fn+`` ` `` | salir al launcher: lo maneja el OS, la app NO lo captura |

- Un solo marco: usar `#include <cpos_keys.h>` (`keys::nav(ks, MENU|GAME|TEXT)`, `keys::isBack`, `keys::moveCursor`); no copiar `hasChar` ni inventar mapeos propios. Test: `sdk/tests/keys_test.cpp`.
- Listas: wrap uniforme (abajo del último => primero). Un cursor visible siempre.
- Excepción documentada: pantallas con entrada de texto (chat, nombres) usan Fn+`;` `.` `,` `/` para flechas, porque sin Fn esas teclas escriben el carácter (meshtastic). Toda otra pantalla: sin Fn.
- WASD como alias solo en juegos y mandos de manejo (`keys::GAME`: snake, tetrix, shell-rc al conducir). Nunca en menús ni listas.
- Barra inferior/ayuda con las teclas activas de la pantalla actual, mismo formato en toda la app.
- Acciones destructivas piden confirmación (Enter para sí, Esc `` ` `` para no).
- Ninguna app debe requerir mouse, teclas Fn adicionales, ni mapear Fn+`` ` ``.
- Verificar con `.claude/scripts/ui-audit.sh [app]`; desviaciones justificadas se anotan en el `CLAUDE.md` de la app.
