---
name: release-app
description: Preparar la publicación de una app (o del OS): bump de versión, CHANGELOG, chequeos. Usar cuando el usuario pida "release", "publicar", "subir versión" de una app.
---
# /release-app <app|os> [patch|minor|major]

1. `git status` y `git diff --stat` de la app para decidir el tipo de bump (fix=patch, feature=minor, rompe settings/ABI=major).
2. Editar `apps/<app>/app.json` `version` y agregar la línea arriba en `CHANGELOG.md` (para `os`: `os/version.txt`).
3. Si cambió `app.json` perms/intents: actualizar README y correr `python3 tools/gen_intents_doc.py`.
4. Lanzar el agente `release-checker`; si hay toolchain, `python3 sdk/tools/build_app.py apps/<app>`.
5. Mostrar el diff resumido y esperar la orden del usuario para commit. NO hacer push, tag ni merge sin pedido explícito. Commit sin atribución de IA.
