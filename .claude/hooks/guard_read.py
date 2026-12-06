#!/usr/bin/env python3
"""PreToolUse(Read): bloquea leer enteros los archivos gigantes/generados (ahorra contexto)."""
import os, re
from _common import load, deny

BIG = re.compile(r"(/catalog\.h|/SGP4\.c|/font_data\.c|/world_ir_codes\.h|/os/build/|/os/build_qemu/|/os/managed_components/|/dist/)")
p = load()
ti = p.get("tool_input") or {}
path = ti.get("file_path", "")
if BIG.search(path) and not ti.get("offset") and not ti.get("limit"):
    deny(f"{os.path.basename(path)} es gigante/generado: no lo leas entero. Usá Grep, o Read con offset+limit.")
