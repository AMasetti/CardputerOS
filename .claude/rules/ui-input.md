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
| `` ` `` o Del | volver un nivel / cancelar (en la raíz de la app: nada); aceptar ambas |
| Fn+`` ` `` | salir al launcher: lo maneja el OS, la app NO lo captura |

- Listas: wrap uniforme (abajo del último => primero). Un cursor visible siempre.
- Excepción documentada: pantallas con entrada de texto (chat, nombres) usan Fn+`;` `.` `,` `/` para flechas, porque sin Fn esas teclas escriben el carácter (meshtastic). Toda otra pantalla: sin Fn.
- WASD como alias solo en juegos (snake, tetrix, karting).
- Barra inferior/ayuda con las teclas activas de la pantalla actual, mismo formato en toda la app.
- Acciones destructivas piden confirmación (Enter para sí, `` ` ``/Del para no).
- Ninguna app debe requerir mouse, teclas Fn adicionales, ni mapear Fn+`` ` ``.
- Verificar con `.claude/scripts/ui-audit.sh [app]`; desviaciones justificadas se anotan en el `CLAUDE.md` de la app.
