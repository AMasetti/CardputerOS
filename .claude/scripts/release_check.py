#!/usr/bin/env python3
"""Chequea reglas de release sobre el diff (working tree + staged contra HEAD).

- Si cambió apps/X/src/** => debe cambiar apps/X/app.json (versión) y apps/X/CHANGELOG.md, y la versión
  del CHANGELOG (primera línea con vX.Y.Z) debe coincidir con app.json.
- Si cambió os/** (código) o sdk/** => debe cambiar os/version.txt.
- Si cambió sdk/include/cpos/abi.h => debe cambiar CPOS_ABI_MINOR/MAJOR.
Con --staged mira solo lo staged. Sale 1 si hay violaciones.
"""
import json, os, re, subprocess, sys

ROOT = subprocess.check_output(["git", "rev-parse", "--show-toplevel"], text=True).strip()
os.chdir(ROOT)
staged = "--staged" in sys.argv

def sh(*a):
    return subprocess.run(a, capture_output=True, text=True).stdout

args = ["git", "diff", "--name-only"] + (["--cached"] if staged else ["HEAD"])
changed = set(sh(*args).split())
if not staged:  # incluir archivos nuevos sin trackear
    changed |= {l[3:] for l in sh("git", "status", "--porcelain").splitlines() if l.startswith("??")}
errs = []
apps = {p.split("/")[1] for p in changed if p.startswith("apps/") and p.count("/") >= 2}
for a in sorted(apps):
    src = [p for p in changed if p.startswith(f"apps/{a}/src/")]
    if not src or not os.path.isfile(f"apps/{a}/app.json"):
        continue
    if f"apps/{a}/app.json" not in changed:
        errs.append(f"{a}: cambió src/ pero no app.json (subir version)")
    if f"apps/{a}/CHANGELOG.md" not in changed:
        errs.append(f"{a}: cambió src/ pero no CHANGELOG.md")
    try:
        ver = json.load(open(f"apps/{a}/app.json"))["version"]
        log = open(f"apps/{a}/CHANGELOG.md").read() if os.path.isfile(f"apps/{a}/CHANGELOG.md") else ""
        m = re.search(r"\bv?(\d+\.\d+\.\d+)\b", log)
        if m and m.group(1) != ver:
            errs.append(f"{a}: CHANGELOG arriba dice {m.group(1)} pero app.json {ver}")
    except Exception as e:
        errs.append(f"{a}: {e}")
os_code = [p for p in changed if (p.startswith("os/") and not p.startswith(("os/build", "os/.cache")) and p != "os/version.txt" and not p.endswith(".md"))
           or (p.startswith("sdk/") and not p.startswith("sdk/tests/") and not p.endswith(".md"))]
if os_code and "os/version.txt" not in changed:
    errs.append("os/ o sdk/ cambiaron pero os/version.txt no (subir versión del OS)")
if "sdk/include/cpos/abi.h" in changed:
    d = sh(*(["git", "diff"] + (["--cached"] if staged else ["HEAD"]) + ["--", "sdk/include/cpos/abi.h"]))
    if not re.search(r"^[+-].*CPOS_ABI_(MINOR|MAJOR)", d, re.M):
        errs.append("abi.h cambió sin subir CPOS_ABI_MINOR/MAJOR")
for e in errs:
    print("RELEASE:", e)
print("release: OK" if not errs else f"release: {len(errs)} problema(s)")
sys.exit(1 if errs else 0)
