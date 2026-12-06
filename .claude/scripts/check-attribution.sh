#!/usr/bin/env bash
# Revisa la historia local: autores distintos de AMasetti y atribución/sesiones de IA en mensajes.
cd "$(git rev-parse --show-toplevel)" || exit 1
rc=0
bad=$(git log master --tags --format='%h %an <%ae>' | grep -v 'AMasetti <augmas15@gmail.com>')
[ -n "$bad" ] && { echo "AUTOR distinto de AMasetti:"; echo "$bad" | head; rc=1; }
hits=$(git log master --tags --format='%h %B' | grep -iE 'claude-session|claude\.ai/code|session_[0-9A-Za-z]{16,}|co-authored-by:.*(claude|anthropic)|noreply@anthropic|generated (with|by) .*claude|🤖' | head)
[ -n "$hits" ] && { echo "ATRIBUCIÓN en mensajes:"; echo "$hits"; rc=1; }
[ $rc -eq 0 ] && echo "attribution: OK"
exit $rc
