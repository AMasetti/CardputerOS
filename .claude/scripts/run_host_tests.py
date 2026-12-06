#!/usr/bin/env python3
"""Corre los host tests (apps/*/test/*_test.cpp y sdk/tests/*_test.cpp).

Comando de cada test: línea `// RUN: ...` (preferida; `$OUT` = binario). Si falta, se toma la primera
línea de comentario que empiece con `g++`/`c++` (uniendo continuaciones con `\\`). Salida corta: una línea
por test y, si falla, las últimas 15 líneas.
Uso: run_host_tests.py [app|sdk ...]
"""
import glob, os, re, subprocess, sys, tempfile

ROOT = subprocess.check_output(["git", "rev-parse", "--show-toplevel"], text=True).strip()
os.chdir(ROOT)

def command_for(path):
    lines = open(path, encoding="utf-8", errors="replace").read().splitlines()[:15]
    for l in lines:
        m = re.match(r"\s*//\s*RUN:\s*(.+)", l)
        if m:
            return m.group(1)
    buf, on = [], False
    for l in lines:
        t = re.sub(r"^\s*//\s?", "", l).rstrip()
        if not on and re.match(r"(g\+\+|c\+\+)(?=\s)", t.strip()):
            on = True
        if on:
            cont = t.endswith("\\")
            buf.append(t.rstrip("\\").strip())
            if not cont:
                break
    if not buf:
        return None
    cmd = " ".join(buf)
    # `c++ ... -o /tmp/x && /tmp/x args` -> $OUT
    m = re.search(r"-o\s+(\S+)", cmd)
    if m:
        cmd = cmd.replace(m.group(1), "$OUT")
    return cmd

def main():
    want = sys.argv[1:]
    tests = sorted(glob.glob("apps/*/test/*_test.cpp") + glob.glob("sdk/tests/*_test.cpp"))
    if want:
        tests = [t for t in tests if any(t.startswith(f"apps/{w}/") or t.startswith(f"{w}/") or w in t for w in want)]
    if not tests:
        print("sin host tests para", want or "el repo"); return 0
    fails = skips = 0
    with tempfile.TemporaryDirectory() as tmp:
        for t in tests:
            cmd = command_for(t)
            if not cmd:
                print(f"SKIP {t} (sin línea RUN/compilación)"); skips += 1; continue
            out = os.path.join(tmp, re.sub(r"\W", "_", t))
            r = subprocess.run(cmd.replace("$OUT", out), shell=True, capture_output=True, text=True, timeout=300)
            if r.returncode == 77:  # convención: dependencia faltante, no es un fallo
                skips += 1
                print(f"SKIP {t} ({(r.stdout + r.stderr).strip().splitlines()[-1] if (r.stdout + r.stderr).strip() else 'dependencia faltante'})")
            elif r.returncode == 0:
                print(f"PASS {t}")
            else:
                fails += 1
                print(f"FAIL {t}")
                print("\n".join((r.stdout + r.stderr).strip().splitlines()[-15:]))
    print(f"-- {len(tests)} tests, {fails} fallan, {skips} salteados")
    return 1 if fails else 0

sys.exit(main())
