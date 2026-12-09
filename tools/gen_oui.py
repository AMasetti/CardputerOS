#!/usr/bin/env python3
"""Builds apps/net-scan/data/oui.bin, the MAC vendor table net-scan reads from its own .elf.

usage: gen_oui.py [SOURCE]    SOURCE is a path or URL of nmap-mac-prefixes (the IEEE OUI registry in
                              one "XXXXXX Vendor" line per assignment); default: nmap's copy on GitHub.

File layout (little endian unless noted):
  header   16 B  "OUI1", n_rec u32, n_names u32, names_off u32 (from the start of the file)
  records  n_rec x 5 B  OUI (3 bytes, big endian, sorted), name index u16
  offsets  (n_names + 1) x u32  start of each name inside the names block
  names    NUL-free UTF-8, at names_off
net-scan binary-searches the records straight from the SD card, so none of this takes RAM.
"""
import re, struct, sys, urllib.request, pathlib

URL = "https://raw.githubusercontent.com/nmap/nmap/master/nmap-mac-prefixes"
OUT = pathlib.Path(__file__).resolve().parent.parent / "apps/net-scan/data/oui.bin"
SHORT = [
    (r"\b(Technologies|Technology)\b", "Tech"), (r"\bElectronics?\b", "Elec"), (r"\bCorporation\b", "Corp"),
    (r"\bCommunications?\b", "Comm"), (r"\bInternational\b", "Intl"), (r"\bManufacturing\b", "Mfg"),
    (r"\bIncorporated\b", ""), (r"\bCompany\b", "Co"), (r"\bLimited\b", ""), (r"\bSystems\b", "Sys"),
    (r"\bTelecommunications?\b", "Telecom"), (r"\bInformation\b", "Info"), (r"\bIndustrial\b", "Ind"),
    (r"\bEnterprises?\b", "Ent"), (r"\bSemiconductors?\b", "Semi"), (r"\bNetworks?\b", "Net"),
]
MAXLEN = 22

def clean(n):
    n = n.strip()
    for pat, rep in SHORT:
        n = re.sub(pat, rep, n)
    n = re.sub(r"[,.]", "", n)
    n = re.sub(r"\s+", " ", n).strip()
    return n.encode("utf-8")[:MAXLEN].decode("utf-8", "ignore").strip()

def main():
    src = sys.argv[1] if len(sys.argv) > 1 else URL
    text = urllib.request.urlopen(src, timeout=60).read().decode("utf-8", "replace") if src.startswith("http") else open(src, encoding="utf-8", errors="replace").read()
    rec = {}
    for line in text.splitlines():
        if not line or line[0] == "#":
            continue
        k, _, n = line.partition("\t") if "\t" in line else line.partition(" ")
        if len(k) != 6:
            continue
        try:
            oui = int(k, 16)
        except ValueError:
            continue
        n = clean(n)
        if not n or n.lower().startswith("ieee registration"):
            continue  # a block sold in smaller pieces: the registry does not say who has it
        rec[oui] = n
    names = sorted(set(rec.values()), key=str.lower)
    idx = {n: i for i, n in enumerate(names)}
    blob = b"".join(n.encode() for n in names)
    offs, o = [], 0
    for n in names:
        offs.append(o)
        o += len(n.encode())
    offs.append(o)
    recs = b"".join(k.to_bytes(3, "big") + struct.pack("<H", idx[rec[k]]) for k in sorted(rec))
    names_off = 16 + len(recs) + 4 * len(offs)
    data = b"OUI1" + struct.pack("<III", len(rec), len(names), names_off) + recs + b"".join(struct.pack("<I", x) for x in offs) + blob
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_bytes(data)
    print(f"{len(rec)} OUIs, {len(names)} names, {len(data)} bytes -> {OUT}")

main()
