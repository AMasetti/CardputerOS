#!/usr/bin/env python3
"""Auditoría mecánica de convenciones de app (heurística; revisar a mano los NO).
Uso: ui_audit.py [app ...]. Columnas: ud=;/. lr=,// ent=Enter back=`/Del ver=APP_VERSION fn=captura Fn
icon/readme/log = archivos obligatorios. Un '.' es OK, 'NO' es faltante, 'CHK' pide mirar a mano."""
import glob, os, re, subprocess, sys

root = subprocess.check_output(["git", "rev-parse", "--show-toplevel"], text=True).strip()
os.chdir(root)
IGN = ("catalog.h", "SGP4", "world_ir_codes.h", "/vendor/")
import json
EXC = json.load(open(os.path.join(os.path.dirname(__file__), "ui_audit_exceptions.json")))
apps = sys.argv[1:] or sorted(d.split("/")[1] for d in glob.glob("apps/*/app.json"))
hdr = f"{'app':<16} ud lr ent back ver fn  icon readme log dbk bar"
print(hdr)
bad = 0
for a in apps:
    files = [f for f in glob.glob(f"apps/{a}/src/**/*.*", recursive=True)
             if f.endswith((".cpp", ".h", ".c")) and not any(i in f for i in IGN)]
    src = "\n".join(open(f, errors="replace").read() for f in files)
    has = lambda rx: bool(re.search(rx, src))
    q = lambda c: has("['\"]" + re.escape(c) + "['\"]") or has('hasChar\\([^)]*"[^"]*' + re.escape(c) + '[^"]*"')
    ud = q(";") and q(".")
    lr = q(",") and q("/")
    ent = has(r"\.enter\b|K_ENTER|'\\n'|'\\r'")
    back = has(r"""['"]`['"]|keys::(isBack|nav|BACK)|K_ESC""")
    ver = has(r"APP_VERSION")
    fn = "CHK" if has(r"\.fn\b") and has(r"'`'") else "."
    icon = os.path.isfile(f"apps/{a}/icon.bin")
    rd = os.path.isfile(f"apps/{a}/README.md")
    lg = os.path.isfile(f"apps/{a}/CHANGELOG.md")
    ex = EXC.get(a, {})
    bar = has(r"cpos_theme|api->theme")  # barra superior y colores del tema del usuario
    # Del usado como "volver": un uso de Del seguido (3 lineas) de una accion de salida de pantalla
    dbk = False
    for fpath in files:
        L = open(fpath, errors="replace").read().split("\n")
        for i, ln in enumerate(L):
            if re.search(r"\b(ks|st|k)\.del\b|K_DEL", ln) and not re.search(r"prevDel|push_back", ln):
                nxt = " ".join(L[i:i + 3])
                if re.search(r"goBack|goNetworks|closeRobot|disconnect|screen\s*=[^=]|view\s*=[^=]", nxt):
                    dbk = True
    def f(b, col):
        if b: return "."
        return "ok*" if col in ex else "NO"
    row = [f(ud, "ud"), f(lr, "lr"), f(ent, "ent"), f(back, "back"), f(ver, "ver"), fn, f(icon, "icon"), f(rd, "readme"), f(lg, "log"), f(not dbk, "dbk"), f(bar, "bar")]
    bad += row.count("NO")
    print(f"{a:<16} {row[0]:<2} {row[1]:<2} {row[2]:<3} {row[3]:<4} {row[4]:<3} {row[5]:<3} {row[6]:<4} {row[7]:<6} {row[8]:<3} {row[9]:<3} {row[10]:<3}")
print(f"-- {bad} huecos (heurística; ok* = excepción justificada en ui_audit_exceptions.json).")
