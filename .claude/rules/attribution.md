# Atribución de IA: prohibida (sin excepciones)

Nunca debe aparecer en commits, PRs, issues, releases (notas), CHANGELOGs, README ni docs:
- Trailers `Co-Authored-By:` de una IA, `Claude-Session: https://claude.ai/code/session_...` o cualquier URL/ID de sesión (`session_...`, `claude.ai/code/...`).
- Frases "Generated with / Written by ... Claude", 🤖, `noreply@anthropic.com`.
- Autor o committer que no sea `AMasetti <augmas15@gmail.com>`.

Cómo se aplica:
- Hook `.claude/hooks/no_ai_attribution.py` (PreToolUse Bash): niega `git commit/tag`, `gh pr|issue create|edit|comment`, `gh release create|edit` y `gh api` sobre pulls/issues/releases si el texto (o el archivo de -F/--body-file/--notes-file) lo contiene.
- Git `commit-msg` en `.githooks/` (activar: `git config core.hooksPath .githooks`) cubre commits hechos fuera de Claude Code.
- Las sesiones web/cloud de Claude Code agregan el trailer `Claude-Session:` por su cuenta: al terminar una, revisar con `.claude/scripts/check-attribution.sh` y limpiar antes de hacer push.
- `settings.json` ya fija `attribution.commit/pr = ""` y `sessionUrl = false`.
- Al escribir scripts o docs que mencionen estos patrones, usar Write/Edit (no heredocs en Bash): el hook escanea el comando completo.
