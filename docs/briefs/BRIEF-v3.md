# BRIEF-v3 — corregir la medición de memoria ejecutable

El Cardputer ya fue probado con `ram-probe 0.1.0`: carga y muestra `Free Heap (KB): 118`.
Al intentar Skypointer, el launcher muestra exactamente:

`code no cut fits: need 29116B, 4 parts, free 70936B, max 31744B`

Interpretación: `free=70936B` es el heap interno total. El `max=31744B` del mensaje actual también viene de `heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)`, porque `fail_msg()` fue implementado así. Eso no mide el recurso que está fallando.

## Objetivo

Corregir sólo la instrumentación de `loader.c` para que el próximo cartel y el log distingan:

- `free8`: `heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)`;
- `max8`: `heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)`;
- `freeexec`: `heap_caps_get_free_size(MALLOC_CAP_EXEC)`;
- `maxexec`: `heap_caps_get_largest_free_block(MALLOC_CAP_EXEC)`.

En la rama de `no cut fits`, `room` se calcula con `MALLOC_CAP_EXEC`, por lo que el mensaje debe incluir `maxexec` y no llamarlo simplemente `max`. Mantener el texto debajo de 96 caracteres si es posible; si no, priorizar `need`, `parts`, `maxexec`, `freeexec`, `free8`, `max8` en ese orden y dejar el log completo.

El log debe conservar los valores completos aunque el cartel sea corto. No cambiar la lógica del loader ni la app Skypointer. No commit, no push, no flash ni monitor serie en esta ronda: sólo editar y compilar/verificar.

## Verificación

- Build del OS con `idf.py build`.
- Revisar que el código usa `MALLOC_CAP_EXEC` para `freeexec`/`maxexec`.
- No modificar `apps/skypointer` ni `apps/ram-probe`.
- Dejar los cambios en working tree.
