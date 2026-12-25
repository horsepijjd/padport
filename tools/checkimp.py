#!/usr/bin/env python3
"""checkimp.py - verifies that modules only import functions the target systems export.

  checkimp.py TARGETDIR MODULE...

TARGETDIR holds the system modules of the oldest target (Windows 3.0: KERNEL.EXE, KRNL286.EXE,
KRNL386.EXE, USER.EXE, GDI.EXE, MMSYSTEM.DLL; Windows NT 3.1: NTOSKRNL.EXE, HAL.DLL,
KERNEL32.DLL, ...), plain or compressed (SZDD). For each import of each MODULE the exporting
system module must exist and export the name (or ordinal); for NE ordinal imports the name
at that ordinal is shown. Modules are looked up by module name: KERNEL in all of KERNEL.EXE,
KRNL286.EXE and KRNL386.EXE. Imports of other modules of the same build (passed on the
command line too) are checked against them. Exit status 1 if anything is missing.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import exedump  # noqa: E402


def index_dir(d):
    mods = {}
    for f in sorted(os.listdir(d)):
        p = os.path.join(d, f)
        if not os.path.isfile(p):
            continue
        try:
            x = exedump.open_exe(p)
        except Exception:
            continue
        if isinstance(x, exedump.NE):
            name = x.modname().upper()
        else:
            name = os.path.splitext(f)[0].upper()
        mods.setdefault(name, []).append((f, x))
    return mods


def exports_of(x):
    ex = x.exports()
    return {n.upper() for n, o in ex}, {o: n for n, o in ex}


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    sysmods = index_dir(sys.argv[1])
    own = {}
    for p in sys.argv[2:]:
        x = exedump.open_exe(p)
        name = x.modname().upper() if isinstance(x, exedump.NE) else os.path.splitext(os.path.basename(p))[0].upper()
        own[name] = [(os.path.basename(p), x)]
    bad = 0
    for p in sys.argv[2:]:
        x = exedump.open_exe(p)
        imps = x.imports()
        print('%s: %d imports' % (os.path.basename(p), len(imps)))
        for imp in imps:
            mod, fn = imp.rsplit('.', 1)
            mod = os.path.splitext(mod)[0] if '.' in mod else mod
            cands = own.get(mod.upper()) or sysmods.get(mod.upper())
            if not cands:
                print('  MISSING MODULE %s' % imp)
                bad += 1
                continue
            for (f, m) in cands:
                names, ords = exports_of(m)
                if fn.startswith('@'):
                    o = int(fn[1:])
                    ok = o in ords
                    label = '%s (%s)' % (imp, ords.get(o, '?'))
                else:
                    ok = fn.upper() in names
                    label = imp
                if not ok:
                    print('  MISSING %s in %s' % (label, f))
                    bad += 1
                elif os.environ.get('VERBOSE'):
                    print('  ok %s in %s' % (label, f))
    if bad:
        print('%d missing' % bad)
        return 1
    print('all imports present')
    return 0


if __name__ == '__main__':
    sys.exit(main())
