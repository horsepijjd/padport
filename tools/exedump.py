#!/usr/bin/env python3
"""exedump.py - lists the exports and imports of NE (Win16) and PE (Win32/NT) files.

  exedump.py exports FILE        exported names with ordinals
  exedump.py imports FILE        imported module.name (or module.@ordinal)
  exedump.py info FILE           format, module name, flags, segments/sections
  exedump.py expand FILE OUT     writes the expanded (SZDD) file

Files compressed with the Microsoft SZDD format (FILE.EX_) are expanded on the fly.
Used by checkimp.py to verify that the drivers only import what each target system exports.
"""
import struct
import sys


def szdd_expand(data):
    """Expands a file compressed by COMPRESS.EXE (SZDD, LZSS with a 4096 byte window)."""
    if data[:8] != b'SZDD\x88\xf0\x27\x33':
        return data
    size = struct.unpack_from('<I', data, 10)[0]
    out = bytearray()
    win = bytearray(b' ' * 4096)
    pos = 4096 - 16
    i = 14
    while i < len(data) and len(out) < size:
        flags = data[i]
        i += 1
        for bit in range(8):
            if i >= len(data) or len(out) >= size:
                break
            if flags & (1 << bit):
                c = data[i]
                i += 1
                out.append(c)
                win[pos] = c
                pos = (pos + 1) & 4095
            else:
                if i + 1 >= len(data):
                    break
                lo, hi = data[i], data[i + 1]
                i += 2
                off = lo | ((hi & 0xF0) << 4)
                ln = (hi & 0x0F) + 3
                for k in range(ln):
                    c = win[(off + k) & 4095]
                    out.append(c)
                    win[pos] = c
                    pos = (pos + 1) & 4095
    return bytes(out[:size])


def load(path):
    with open(path, 'rb') as f:
        return szdd_expand(f.read())


def ne_names(data, off, end=None):
    """Reads a resident or non-resident name table: (name, ordinal) pairs."""
    res = []
    first = True
    while True:
        if end is not None and off >= end:
            break
        ln = data[off]
        if ln == 0:
            break
        name = data[off + 1:off + 1 + ln].decode('latin-1')
        ordv = struct.unpack_from('<H', data, off + 1 + ln)[0]
        off += 3 + ln
        if first:
            res.append((name, 0))  # module name / description
            first = False
        else:
            res.append((name, ordv))
    return res


class NE:
    def __init__(self, data, ne):
        self.data, self.ne = data, ne
        h = struct.unpack_from('<2sBBHHI' + 'H' * 16 + 'IHHH', data, ne)
        (self.sig, self.ver, self.rev, self.enttab, self.cbenttab, self.crc, self.flags,
         self.autodata, self.heap, self.stack, self.ip, self.cs, self.sp, self.ss,
         self.cseg, self.cmod, self.cbnrestab, self.segtab, self.rsrctab, self.restab,
         self.modtab, self.imptab, self.nrestab, self.cmovent, self.align, self.cres) = h
        if self.align == 0:
            self.align = 9
        self.os, self.flags2 = data[ne + 0x36], data[ne + 0x37]
        self.expver = struct.unpack_from('<H', data, ne + 0x3E)[0]

    def modname(self):
        return ne_names(self.data, self.ne + self.restab)[0][0]

    def exports(self):
        r = ne_names(self.data, self.ne + self.restab)[1:]
        if self.cbnrestab:
            r += ne_names(self.data, self.nrestab, self.nrestab + self.cbnrestab)[1:]
        return sorted(r, key=lambda x: x[1])

    def module_refs(self):
        mods = []
        for k in range(self.cmod):
            o = struct.unpack_from('<H', self.data, self.ne + self.modtab + 2 * k)[0]
            p = self.ne + self.imptab + o
            ln = self.data[p]
            mods.append(self.data[p + 1:p + 1 + ln].decode('latin-1'))
        return mods

    def segments(self):
        segs = []
        for k in range(self.cseg):
            off, ln, fl, mn = struct.unpack_from('<HHHH', self.data, self.ne + self.segtab + 8 * k)
            segs.append((off << self.align, ln or 0x10000, fl, mn or 0x10000))
        return segs

    def entry(self, ordinal):
        """Returns (segment, offset) of an exported ordinal from the entry table."""
        p = self.ne + self.enttab
        o = 1
        while True:
            cnt = self.data[p]
            if cnt == 0:
                return None
            ind = self.data[p + 1]
            p += 2
            for k in range(cnt):
                if ind == 0:
                    pass
                elif ind == 0xFF:
                    fl, _, seg, off = struct.unpack_from('<BHBH', self.data, p)
                    if o == ordinal:
                        return (seg, off)
                    p += 6
                    o += 1
                    continue
                else:
                    fl, off = struct.unpack_from('<BH', self.data, p)
                    if o == ordinal:
                        return (ind, off)
                    p += 3
                    o += 1
                    continue
                o += 1

    def imports(self):
        mods = self.module_refs()
        out = set()
        for (off, ln, fl, mn) in self.segments():
            if not (fl & 0x100) or off == 0:  # no relocations
                continue
            rp = off + ln
            if ln == 0x10000 and off:
                rp = off + 0x10000
            n = struct.unpack_from('<H', self.data, rp)[0]
            for k in range(n):
                atype, rtype, soff, a, b = struct.unpack_from('<BBHHH', self.data, rp + 2 + 8 * k)
                kind = rtype & 3
                if kind == 1:
                    out.add('%s.@%d' % (mods[a - 1], b))
                elif kind == 2:
                    p = self.ne + self.imptab + b
                    ln2 = self.data[p]
                    out.add('%s.%s' % (mods[a - 1], self.data[p + 1:p + 1 + ln2].decode('latin-1')))
        return sorted(out)


class PE:
    def __init__(self, data, pe):
        self.data, self.pe = data, pe
        self.machine, self.nsec, _, _, _, self.optsz, self.chars = struct.unpack_from('<HHIIIHH', data, pe + 4)
        self.opt = pe + 24
        self.magic = struct.unpack_from('<H', data, self.opt)[0]
        self.subsys = struct.unpack_from('<H', data, self.opt + 68)[0]
        self.osver = struct.unpack_from('<HH', data, self.opt + 40)
        self.subver = struct.unpack_from('<HH', data, self.opt + 48)
        self.imagebase = struct.unpack_from('<I', data, self.opt + 28)[0]
        nrva = struct.unpack_from('<I', data, self.opt + 92)[0]
        self.dirs = [struct.unpack_from('<II', data, self.opt + 96 + 8 * k) for k in range(nrva)]
        self.secs = []
        so = self.opt + self.optsz
        for k in range(self.nsec):
            name = data[so + 40 * k:so + 40 * k + 8].rstrip(b'\0').decode('latin-1')
            vsz, va, rsz, rptr = struct.unpack_from('<IIII', data, so + 40 * k + 8)
            ch = struct.unpack_from('<I', data, so + 40 * k + 36)[0]
            self.secs.append((name, va, vsz, rptr, rsz, ch))

    def rva2off(self, rva):
        for (name, va, vsz, rptr, rsz, ch) in self.secs:
            if va <= rva < va + max(vsz, rsz):
                return rva - va + rptr
        return rva

    def cstr(self, rva):
        o = self.rva2off(rva)
        e = self.data.index(b'\0', o)
        return self.data[o:e].decode('latin-1')

    def exports(self):
        rva, sz = self.dirs[0]
        if not rva:
            return []
        o = self.rva2off(rva)
        (_, _, _, _, namerva, base, nfun, nnames, funrva, namesrva, ordrva) = struct.unpack_from('<IIHHIIIIIII', self.data, o)
        res = []
        for k in range(nnames):
            nr = struct.unpack_from('<I', self.data, self.rva2off(namesrva) + 4 * k)[0]
            ordi = struct.unpack_from('<H', self.data, self.rva2off(ordrva) + 2 * k)[0]
            res.append((self.cstr(nr), ordi + base))
        return sorted(res, key=lambda x: x[1])

    def imports(self):
        rva, sz = self.dirs[1]
        out = []
        if not rva:
            return out
        o = self.rva2off(rva)
        while True:
            ilt, _, _, namerva, iat = struct.unpack_from('<IIIII', self.data, o)
            if not namerva:
                break
            mod = self.cstr(namerva)
            t = self.rva2off(ilt or iat)
            while True:
                v = struct.unpack_from('<I', self.data, t)[0]
                if not v:
                    break
                if v & 0x80000000:
                    out.append('%s.@%d' % (mod, v & 0xFFFF))
                else:
                    out.append('%s.%s' % (mod, self.cstr(v + 2)))
                t += 4
            o += 20
        return out


def open_exe(path):
    data = load(path)
    if data[:2] != b'MZ':
        raise ValueError('%s: not an MZ executable' % path)
    lfanew = struct.unpack_from('<I', data, 0x3C)[0]
    sig = data[lfanew:lfanew + 2]
    if sig == b'NE':
        return NE(data, lfanew)
    if data[lfanew:lfanew + 4] == b'PE\0\0':
        return PE(data, lfanew)
    raise ValueError('%s: not an NE or PE executable' % path)


def main():
    if len(sys.argv) == 4 and sys.argv[1] == 'expand':
        with open(sys.argv[3], 'wb') as f:
            f.write(load(sys.argv[2]))
        return 0
    if len(sys.argv) != 3 or sys.argv[1] not in ('exports', 'imports', 'info'):
        print(__doc__)
        return 2
    x = open_exe(sys.argv[2])
    if sys.argv[1] == 'exports':
        for name, o in x.exports():
            print('%5d %s' % (o, name))
    elif sys.argv[1] == 'imports':
        for i in x.imports():
            print(i)
    else:
        if isinstance(x, NE):
            print('NE module %s, flags %04x, exe version %04x, os %d, %d segments, autodata %d' %
                  (x.modname(), x.flags, x.expver, x.os, x.cseg, x.autodata))
            for k, (off, ln, fl, mn) in enumerate(x.segments(), 1):
                print('  seg %d: file %06x len %05x flags %04x minalloc %05x' % (k, off, ln, fl, mn))
            print('  modules: ' + ' '.join(x.module_refs()))
        else:
            print('PE machine %04x, subsystem %d, os %d.%d, subsys %d.%d, base %08x' %
                  (x.machine, x.subsys, x.osver[0], x.osver[1], x.subver[0], x.subver[1], x.imagebase))
            for s in x.secs:
                print('  %-8s va %08x vsz %06x raw %06x rsz %06x ch %08x' % s)
    return 0


if __name__ == '__main__':
    sys.exit(main())
