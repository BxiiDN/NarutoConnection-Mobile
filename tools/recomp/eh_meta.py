"""
Metadata penanganan exception x64 dari PE asli (dipakai x64recomp.py saat lifting).

Dibaca dari .pdata/.xdata image, bukan ditebak:
  * jenis handler tiap RUNTIME_FUNCTION: __CxxFrameHandler4 (FH4), __CxxFrameHandler3 (FH3),
    __C_specific_handler (SEH), atau pembungkus GS lokal (__GSHandlerCheck_EH4/_EH/_SEH) yang memanggilnya;
  * funclet catch / unwind, destruktor (FH4 DtorWithObj), filter dan handler __finally -> akar lifting;
  * titik lanjut (continuation) setelah catch dan target __except -> label "resume" fungsi induk.
Format FH4 mengikuti ehdata4_export.h MSVC (bilangan terkompresi, peta unwind/try/handler/IP-ke-state).
"""
import struct

from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone import x86 as X

FH3_MAGIC = (0x19930520, 0x19930521, 0x19930522)
THROW_NAMES = {'_CxxThrowException'}
SETJMP_NAMES = {'_setjmp', '__intrinsic_setjmp', '_setjmpex', '__intrinsic_setjmpex', 'setjmp'}
KIND = {'none': 0, 'fh3': 3, 'fh4': 4, 'seh': 5}
_NEG = [1, 2, 1, 3, 1, 2, 1, 4, 1, 2, 1, 3, 1, 2, 1, 5]


class EhMeta:
    def __init__(self, img):
        self.img = img
        self.pe = img.pe
        self.base = img.base
        self.md = Cs(CS_ARCH_X86, CS_MODE_64)
        self.md.detail = True
        self.handler_kind = {}      # va handler -> 'fh4' | 'fh3' | 'seh' | 'none' | 'unknown'
        self.func_handler = {}      # va awal RUNTIME_FUNCTION -> (va handler, rva data handler, flags)
        ex = self.pe.OPTIONAL_HEADER.DATA_DIRECTORY[3]
        raw = self.pe.get_data(ex.VirtualAddress, ex.Size) if ex.Size else b''
        self.rf = {}                # va awal -> va akhir
        for b, e, u in struct.iter_unpack('<III', raw):
            self.rf[self.base + b] = self.base + e
            if u & 1:
                continue
            hdr = self.pe.get_data(u, 4)
            fl = hdr[0] >> 3
            if fl & 4 or not fl & 3:
                continue
            off = u + 4 + 2 * ((hdr[2] + 1) & ~1)
            h = self.base + self.u32(off)
            self.func_handler[self.base + b] = (h, off + 4, fl)
        for h in set(v[0] for v in self.func_handler.values()):
            self.handler_kind[h] = self.classify(h)
        # Slot IAT untuk setjmp; thunk `jmp [slot]` dikenali lewat thunk_import()
        self.setjmp_slots = {sl for sl, (dll, nm) in img.iat.items() if nm in SETJMP_NAMES}

    # ---------- baca image ----------
    def u32(self, rva):
        return struct.unpack('<I', self.pe.get_data(rva, 4))[0]

    def i32(self, rva):
        return struct.unpack('<i', self.pe.get_data(rva, 4))[0]

    def u8(self, rva):
        return self.pe.get_data(rva, 1)[0]

    def ru(self, rva):
        """ReadUnsigned FH4: panjang dari bit rendah byte pertama."""
        n = _NEG[self.u8(rva) & 15]
        if n == 5:
            return self.u32(rva + 1), rva + 5
        v = int.from_bytes(self.pe.get_data(rva, n), 'little') >> n
        return v, rva + n

    def thunk_import(self, va):
        """(dll, nama) jika va adalah thunk `jmp qword ptr [rip+X]` ke slot IAT."""
        try:
            b = self.img.code(va, 6)
        except Exception:
            return None
        if b[:2] != b'\xff\x25':
            return None
        return self.img.iat.get(va + 6 + struct.unpack('<i', b[2:6])[0])

    # ---------- klasifikasi handler ----------
    def _kind_of_import(self, imp):
        if not imp:
            return None
        nm = imp[1]
        if nm == '__CxxFrameHandler4':
            return 'fh4'
        if nm == '__CxxFrameHandler3':
            return 'fh3'
        if nm == '__C_specific_handler':
            return 'seh'
        if nm.startswith('__GSHandlerCheck'):
            return 'none'
        return 'unknown'

    def classify(self, h):
        k = self._kind_of_import(self.thunk_import(h))
        if k:
            return k
        # Pembungkus GS lokal: telusuri kode linear sampai ret; jenisnya ditentukan oleh handler EH yang dipanggil.
        seen = 'none'
        try:
            code = self.img.code(h, 0x100)
        except Exception:
            return 'unknown'
        for i in self.md.disasm(code, h):
            if i.mnemonic in ('call', 'jmp') and i.operands[0].type == X.X86_OP_IMM:
                t = i.operands[0].imm
                k = self._kind_of_import(self.thunk_import(t))
                if k in ('fh4', 'fh3', 'seh'):
                    return k
            if i.mnemonic in ('ret', 'int3') or (i.mnemonic == 'jmp' and i.operands[0].type != X.X86_OP_IMM):
                break
        return seen

    def throwinfo_roots(self, va):
        """Fungsi yang dirujuk ThrowInfo di va (destruktor objek + copy constructor CatchableType, semuanya RVA:
        tidak punya relokasi, jadi tidak terlihat dari tabel pointer). None bila va bukan ThrowInfo yang masuk akal."""
        rva = va - self.base
        try:
            attr, unw, fwd, cta = struct.unpack('<IiiI', self.pe.get_data(rva, 16))
            if attr > 0x1F or not cta or cta >= self.pe.OPTIONAL_HEADER.SizeOfImage:
                return None
            n = self.i32(cta)
            if not 0 < n <= 128:
                return None
            out = set()
            if unw:
                if not self.img.is_exec(self.base + unw):
                    return None
                out.add(self.base + unw)
            for k in range(n):
                ct = self.i32(cta + 4 + 4 * k)
                props, td, _, _, _, size, copy = struct.unpack('<IiiiiIi', self.pe.get_data(ct, 28))
                if props > 0x1F or not td:
                    return None
                if copy:
                    if not self.img.is_exec(self.base + copy):
                        return None
                    out.add(self.base + copy)
            return out
        except Exception:
            return None

    # ---------- per fungsi ----------
    def for_function(self, entry):
        """-> (akar: set va, resume: set va). Kosong jika fungsi tanpa handler EH."""
        roots, resume = set(), set()
        if entry not in self.func_handler:
            return roots, resume
        h, drva, _ = self.func_handler[entry]
        kind = self.handler_kind.get(h)
        end = self.rf.get(entry, entry)
        if kind == 'fh4':
            self._fh4(entry, self.i32(drva), roots, resume)
        elif kind == 'fh3':
            self._fh3(entry, self.i32(drva), roots, resume)
        elif kind == 'seh':
            n = self.u32(drva)
            for k in range(n):
                b, e, ha, jt = struct.unpack('<IIII', self.pe.get_data(drva + 4 + 16 * k, 16))
                if ha > 1:
                    roots.add(self.base + ha)
                if jt:
                    resume.add(self.base + jt)
        resume = {r for r in resume if self.owner(r) == self.owner(entry)}
        return roots, resume

    def owner(self, va):
        r = self.img.func_range(va)
        return self.img.pdata_owner[r[0]] if r else None

    def _scan_cont(self, funclet, parent, resume):
        """Funclet catch mengembalikan alamat lanjut di rax: `lea rax, [rip+X]` dengan X di fungsi induk."""
        end = self.rf.get(funclet, funclet + 0x400)
        try:
            code = self.img.code(funclet, end - funclet)
        except Exception:
            return
        po = self.owner(parent)
        for i in self.md.disasm(code, funclet):
            if i.mnemonic == 'lea' and len(i.operands) == 2 and i.operands[1].type == X.X86_OP_MEM \
                    and i.reg_name(i.operands[0].reg) == 'rax' and i.reg_name(i.operands[1].mem.base) == 'rip':
                t = i.address + i.size + i.operands[1].mem.disp
                if self.owner(t) == po:
                    resume.add(t)

    def _fh4(self, entry, fi, roots, resume):
        p = fi
        hdr = self.u8(p); p += 1
        if hdr & 4:
            _, p = self.ru(p)
        uwm = tbm = 0
        if hdr & 8:
            uwm = self.i32(p); p += 4
        if hdr & 16:
            tbm = self.i32(p); p += 4
        if hdr & 2:
            raise ValueError(f"FH4 terpisah (isSeparated) di {entry:#x} belum didukung")
        if uwm:
            q = uwm
            n, q = self.ru(q)
            for _ in range(n):
                v, q = self.ru(q)
                t = v & 3
                if t in (1, 2):
                    a = self.i32(q); q += 4
                    _, q = self.ru(q)
                    roots.add(self.base + a)
                elif t == 3:
                    a = self.i32(q); q += 4
                    roots.add(self.base + a)
        if tbm:
            q = tbm
            n, q = self.ru(q)
            for _ in range(n):
                _, q = self.ru(q); _, q = self.ru(q); _, q = self.ru(q)
                ha = self.i32(q); q += 4
                r = ha
                nh, r = self.ru(r)
                for _ in range(nh):
                    hh = self.u8(r); r += 1
                    if hh & 1:
                        _, r = self.ru(r)
                    if hh & 2:
                        r += 4
                    if hh & 4:
                        _, r = self.ru(r)
                    fun = self.base + self.i32(r); r += 4
                    roots.add(fun)
                    nca = (hh >> 4) & 3
                    for _ in range(nca):
                        if hh & 8:
                            resume.add(self.base + self.i32(r)); r += 4
                        else:
                            v, r = self.ru(r)
                            resume.add(entry + v)
                    if not nca:
                        self._scan_cont(fun, entry, resume)

    def _fh3(self, entry, fi, roots, resume):
        magic = self.u32(fi) & 0x1FFFFFFF
        if magic not in FH3_MAGIC:
            raise ValueError(f"FuncInfo FH3 tidak dikenal di {entry:#x}: {magic:#x}")
        maxs, uwm, ntry, tbm = struct.unpack('<iiIi', self.pe.get_data(fi + 4, 16))
        for k in range(maxs if uwm else 0):
            _, a = struct.unpack('<ii', self.pe.get_data(uwm + 8 * k, 8))
            if a:
                roots.add(self.base + a)
        for k in range(ntry):
            lo, hi, ch, nc, ha = struct.unpack('<iiiii', self.pe.get_data(tbm + 20 * k, 20))
            for j in range(nc):
                adj, dt, dco, dh, df = struct.unpack('<IiiiI', self.pe.get_data(ha + 20 * j, 20))
                fun = self.base + dh
                roots.add(fun)
                self._scan_cont(fun, entry, resume)
