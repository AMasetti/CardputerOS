#!/usr/bin/env python3
"""PreToolUse(Bash): comandos peligrosos y chequeo de release antes de `git commit`."""
import re, subprocess
from _common import load, deny, tail

p = load()
cmd = (p.get("tool_input") or {}).get("command", "")
cwd = p.get("cwd") or "."
is_commit = re.search(r"\bgit\b[^\n;|&]*\bcommit\b", cmd)

if re.search(r"git\s+push\b[^\n;|&]*(--force\b|--force-with-lease|\s-f\b)", cmd):
    deny("force-push bloqueado: pedile confirmación explícita al usuario.")
elif re.search(r"git\s+(filter-branch|filter-repo|reset\s+--hard|clean\s+-[a-z]*f)", cmd):
    deny("Operación destructiva de git bloqueada: confirmá con el usuario primero.")
elif re.search(r"rm\s+-[a-z]*r[a-z]*f?\s+[^\n;|&]*(\bdist\b|os/build|\.git\b|apps/[^/\s]+/?(\s|$))", cmd):
    deny("rm -rf sobre dist/, os/build, .git o una app entera: confirmá con el usuario.")
elif is_commit:
    all_flag = re.search(r"(\s-[a-zA-Z]*a[a-zA-Z]*\b|--all\b)", cmd)
    args = ["python3", ".claude/scripts/release_check.py"] + ([] if all_flag else ["--staged"])
    try:
        r = subprocess.run(args, cwd=cwd, capture_output=True, text=True, timeout=30)
        if r.returncode != 0:
            deny("Chequeo de release falló (subir version/CHANGELOG/os version):\n" + tail(r.stdout))
    except Exception:
        pass
