#!/usr/bin/env python3
"""Static RAM budget of CardputerOS app ELFs (no toolchain needed).

usage: mem_report.py DIR_WITH_ELFS [--baseline-free BYTES] [--canvas-apps a,b,c]

For every *.elf it prints what the loader will put in RAM:
  code   .text, literals included  -> executable RAM (MALLOC_CAP_EXEC)
  rodata read-only data            -> normal RAM, because the data segment is copied whole
  data   .data
  bss    .bss
and, with --baseline-free (heap a minimal app sees), how much is left before the app allocates
anything itself. It also lists functions that are byte-identical in several apps (candidates to
live once in the OS image instead of in every app).
"""
import argparse, collections, glob, os, struct

def parse(fn):
    d = open(fn, "rb").read()
    (_, _, _, _, _, phoff, shoff, _, _, _, phn, _, shn, shsi) = struct.unpack_from("<16sHHIIIIIHHHHHH", d, 0)
    code = data = 0
    for i in range(phn):
        t, _, _, _, _, ms, fl, _ = struct.unpack_from("<8I", d, phoff + i * 32)
        if t == 1:
            if fl & 1: code = ms
            else: data = ms
    sh = [struct.unpack_from("<10I", d, shoff + i * 40) for i in range(shn)]
    so = sh[shsi][4]
    secs = {}
    for s in sh:
        secs[d[so + s[0]:d.index(b"\0", so + s[0])].decode()] = s[5]
    funcs = []
    for s in sh:
        if s[1] != 2: continue
        st = sh[s[6]]
        for k in range(s[5] // 16):
            n, v, sz, info, _, _ = struct.unpack_from("<IIIBBH", d, s[4] + k * 16)
            if (info & 0xF) == 2 and sz:
                funcs.append((d[st[4] + n:d.index(b"\0", st[4] + n)].decode(), sz))
    return dict(file=len(d), code=code, ro=secs.get(".rodata", 0), data=secs.get(".data", 0),
                bss=secs.get(".bss", 0), funcs=funcs)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dir")
    ap.add_argument("--baseline-free", type=int, default=0)
    a = ap.parse_args()
    apps = {os.path.basename(f).rsplit("-v", 1)[0]: parse(f) for f in sorted(glob.glob(os.path.join(a.dir, "*.elf")))}
    print("%-16s %8s %8s %8s %6s %7s %9s %s" % ("app", "code", "rodata", "data", "bss", "static", "of free", ""))
    for n, r in apps.items():
        st = r["code"] + r["ro"] + r["data"] + r["bss"]
        pct = "%3d%%" % (100 * st // a.baseline_free) if a.baseline_free else ""
        print("%-16s %8d %8d %8d %6d %7d %9s" % (n, r["code"], r["ro"], r["data"], r["bss"], st, pct))
    seen = collections.defaultdict(set)
    for n, r in apps.items():
        for f in r["funcs"]: seen[f].add(n)
    red = sum(sz * (len(v) - 1) for (_, sz), v in seen.items() if len(v) > 1)
    print("\nbyte-identical functions repeated across apps: %d B redundant (kept once)" % red)

if __name__ == "__main__":
    main()
