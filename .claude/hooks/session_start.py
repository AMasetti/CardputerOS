#!/usr/bin/env python3
"""SessionStart: resumen corto del repo (en vez de reconstruirlo)."""
import os, subprocess
def sh(*a):
    return subprocess.run(a, capture_output=True, text=True).stdout.strip()
ver = open("os/version.txt").read().strip() if os.path.exists("os/version.txt") else "?"
st = sh("git", "status", "--short").splitlines()
print(f"CardputerOS | rama {sh('git','branch','--show-current')} | OS v{ver} | {len(st)} archivos cambiados")
print("\n".join(st[:12]) + ("\n..." if len(st) > 12 else ""))
print("Último commit:", sh("git", "log", "-1", "--format=%h %s"))
print("Comandos: .claude/scripts/{check-all,run-host-tests,ui-audit}.sh | rules por ruta en .claude/rules/")
