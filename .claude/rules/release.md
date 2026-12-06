---
paths:
  - "apps/*/app.json"
  - "apps/*/CHANGELOG.md"
  - "os/version.txt"
  - ".github/**"
---
# Release

- Tag por app `<name>-vX.Y.Z`; OS `os-vX.Y.Z`. Un push a master publica toda versión sin release.
- Nunca reusar una versión ya publicada: subir semver (patch fix, minor feature, major rompe settings/ABI).
- `CHANGELOG.md` de la app: una línea por versión, la más nueva arriba.
- Commit y PR sin atribución de IA. No hacer push/merge sin pedido explícito del usuario.
- `.claude/scripts/check-all.sh` verde (o fallas explicadas) antes de pedir push.
