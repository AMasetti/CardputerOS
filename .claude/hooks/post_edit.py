#!/usr/bin/env python3
"""PostToolUse(Edit|Write): recordatorios por ruta y host tests de la app editada (solo informa si falla)."""
import os, re, subprocess
from _common import load, context, tail

p = load()
path = (p.get("tool_input") or {}).get("file_path", "")
root = p.get("cwd") or "."
notes = []

if path.endswith("sdk/include/cpos/abi.h"):
    notes.append("Editaste abi.h: solo append al final de tablas, subir CPOS_ABI_MINOR y os/version.txt; correr el agente abi-reviewer.")
m = re.search(r"/apps/([^/]+)/(src|test)/", path)
if m:
    app = m.group(1)
    if os.path.isdir(os.path.join(root, "apps", app, "test")):
        try:
            r = subprocess.run([".claude/scripts/run-host-tests.sh", app], cwd=root, capture_output=True, text=True, timeout=120)
            if r.returncode != 0:
                notes.append(f"Host tests de {app} FALLAN:\n" + tail(r.stdout + r.stderr, 20))
        except Exception:
            pass
    if m.group(2) == "src":
        notes.append(f"Recordatorio: al cerrar, subir version en apps/{app}/app.json + CHANGELOG.md.")
if notes:
    context("PostToolUse", "\n".join(notes))
