#!/usr/bin/env python3
"""dist/windows/needs.py FILE..: the DLLs each Windows program or plugin asks for as it loads, read in its import table (28 Dec 2026).
1 when one of them isn't Windows' own (Visual C++'s runtime, MinGW's ..): a PC without it could not load the plugin, and nothing would say why."""
import struct, sys

THEIRS = ("vcruntime", "msvcp", "concrt", "vcomp", "libgcc", "libstdc", "libwinpthread")


def imports(path):
    d = open(path, "rb").read()
    pe = struct.unpack_from("<I", d, 0x3C)[0]
    if d[pe:pe + 4] != b"PE\0\0":
        raise SystemExit(f"{path}: not a Windows program")
    n, opt = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
    o = pe + 24
    dirs = o + (112 if struct.unpack_from("<H", d, o)[0] == 0x20B else 96)
    sect = [struct.unpack_from("<IIII", d, o + opt + 40 * i + 8) for i in range(n)]   # size, address, size in the file, place in the file

    def at(rva):
        for size, va, raw, off in sect:
            if va <= rva < va + max(size, raw):
                return rva - va + off
        raise SystemExit(f"{path}: its import table can't be read")
    out = []
    for entry, step, name in ((1, 20, 12), (13, 32, 4)):                              # asked for as it loads; asked for later (delay loaded)
        rva = struct.unpack_from("<I", d, dirs + 8 * entry)[0]
        while rva:
            who = struct.unpack_from("<I", d, at(rva) + name)[0]
            if not who:
                break
            p = at(who)
            out.append(d[p:d.index(b"\0", p)].decode("latin-1"))
            rva += step
    return out


bad = 0
for f in sys.argv[1:]:
    dlls = imports(f)
    missing = [x for x in dlls if x.lower().startswith(THEIRS)]
    print(f"{f}: {', '.join(dlls)}")
    if missing or not dlls:
        print(f"::error::{f} needs {', '.join(missing) or 'nothing at all: read wrong'}")
        bad = 1
sys.exit(bad)
