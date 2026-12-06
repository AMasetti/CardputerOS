#!/usr/bin/env bash
# Corre host tests y, si hay toolchain xtensa, compila cada app. Salida: una línea por app.
cd "$(git rev-parse --show-toplevel)" || exit 1
rc=0
echo "== host tests"; .claude/scripts/run-host-tests.sh || rc=1
echo "== consistencia de versiones"
python3 .claude/scripts/release_check.py || rc=1
if command -v xtensa-esp32s3-elf-gcc >/dev/null || ls ~/.espressif/tools/xtensa-esp-elf >/dev/null 2>&1; then
  echo "== build de apps"
  for d in apps/*/; do
    [ -f "$d/app.json" ] || continue
    if python3 sdk/tools/build_app.py "$d" --out /tmp/cpos-out >/tmp/cpos-build.log 2>&1; then echo "OK   $d"
    else echo "FAIL $d"; tail -8 /tmp/cpos-build.log; rc=1; fi
  done
else
  echo "== build de apps: SALTEADO (sin toolchain xtensa; lo hace el CI)"
fi
exit $rc
