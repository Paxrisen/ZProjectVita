#!/usr/bin/env python3
"""Uebersetzt den x86-Code von Z.exe nach C.   Aufruf: recomp_z.py Z.exe gen/
Der erzeugte Code enthaelt Spielcode: nur fuer den eigenen Gebrauch, nie veroeffentlichen."""
import sys, os, hashlib, collections
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'py'))      # Patcher: mitgelieferte Module
import pefile
import capstone as cs
from capstone import x86 as X

KNOWN = {'ed5b16c486824c0761235dbdffcb3cda7e9f9df6188186aef7f662981a44e43e': 'GOG 2014'}
EXE, OUT = sys.argv[1], sys.argv[2]
BLK = '--block' in sys.argv      # nur fuer den Abschnittstest: jeder Codeabschnitt einzeln anspringbar
raw = open(EXE, 'rb').read()
sha = hashlib.sha256(raw).hexdigest()
if sha not in KNOWN: print('WARNUNG: unbekannte Z.exe', sha)
pe = pefile.PE(data=raw)
B = pe.OPTIONAL_HEADER.ImageBase
tx = pe.sections[0]
T0 = B + tx.VirtualAddress; T1 = T0 + tx.Misc_VirtualSize
img = bytes(pe.get_memory_mapped_image()).ljust(pe.OPTIONAL_HEADER.SizeOfImage, b'\0')
rd = lambda va: int.from_bytes(img[va - B:va - B + 4], 'little')
intext = lambda v: T0 <= v < T1
imports = []      # (slot, dll, name)
for d in pe.DIRECTORY_ENTRY_IMPORT:
    for i in d.imports: imports.append((i.address, d.dll.decode(), (i.name or b'ord_%d' % (i.ordinal or 0)).decode()))
imports.sort()
WS = {'ord_1': 'accept', 'ord_2': 'bind', 'ord_3': 'closesocket', 'ord_4': 'connect'}
iat = {s: (k, d, n) for k, (s, d, n) in enumerate(imports)}
rel = sorted(B + r.rva for b in pe.DIRECTORY_ENTRY_BASERELOC for r in b.entries if r.type == 3)
relset = set(rel)
md = cs.Cs(cs.CS_ARCH_X86, cs.CS_MODE_32); md.detail = True

def cident(n):
    n = {'??2@YAPAXI@Z': 'op_new', '??3@YAXPAX@Z': 'op_delete', '??1type_info@@UAE@XZ': 'type_info_dtor'}.get(n, n)
    return 'imp_' + ''.join(c if c.isalnum() or c == '_' else '_' for c in n)

# ---------------------------------------------------------------- Dekodieren
class I:
    __slots__ = ('a', 'n', 'm', 'op', 'pre', 'seg', 'rimm', 'rdisp', 'txt')
_cache = {}
def dec(a):
    r = _cache.get(a)
    if r is None:
        if not intext(a): return None
        c = next(md.disasm(img[a - B:a - B + 16], a, 1), None)
        if c is None: return None
        r = I(); r.a = a; r.n = a + c.size; r.m = c.mnemonic; r.op = c.operands; r.pre = c.prefix[0]
        r.seg = c.prefix[1]; r.txt = (c.mnemonic + ' ' + c.op_str).strip()
        r.m = r.m.split(' ')[-1]
        r.rimm = bool(c.imm_offset) and a + c.imm_offset in relset
        r.rdisp = bool(c.disp_offset) and a + c.disp_offset in relset
        _cache[a] = r
    return r

# Diese Funktionen ersetzt src/z_ui.c (f_xxx); das Original heisst dann o_xxx
HOOK = {0x46ade0, 0x468fc0, 0x469450, 0x46a1a0, 0x4688b0, 0x46a3c0, 0x4662a0, 0x4666c0, 0x465cb0,
        0x427310, 0x4416b0, 0x441940, 0x441bf0, 0x441d80, 0x441f50, 0x437170, 0x4318f0, 0x46f6d0, 0x46c030}
# Zahlen im Spielcode, die eine eigene Variable ersetzt: Befehlsverzoegerung im Mehrspieler (Original 20 Schritte)
IMMVAR = {0x45ec0d: 'z_delay', 0x46c725: 'z_delay'}
STOP = {'ret', 'int3', 'hlt', 'ud2'}
tabstart = set()
def table(t):
    k, r = t, []
    while k in relset and intext(rd(k)) and (k == t or k not in tabstart): r.append(rd(k)); k += 4
    return r
def is_jt(i):
    if i.m != 'jmp' or i.op[0].type != X.X86_OP_MEM: return None
    m = i.op[0].mem
    if m.scale == 4 and m.index and not m.base and intext(m.disp & 0xffffffff): return m.disp & 0xffffffff
    return None

def explore(entry, funcs):
    """Alle Befehle der Funktion ab entry -> dict addr->I"""
    seen = {}; st = [entry]
    while st:
        a = st.pop()
        while a not in seen:
            if a != entry and a in funcs: break
            i = dec(a)
            if i is None: break
            seen[a] = i
            if i.m == 'jmp':
                t = is_jt(i)
                if t: tabstart.add(t); st += table(t)
                elif i.op[0].type == X.X86_OP_IMM: st.append(i.op[0].imm & 0xffffffff)
                break
            if i.m in STOP or (i.m == 'int' and i.op[0].imm == 0x29): break
            if i.m[0] == 'j' or i.m.startswith('loop'): st.append(i.op[0].imm & 0xffffffff)
            a = i.n
    return seen

def discover():
    funcs = {B + pe.OPTIONAL_HEADER.AddressOfEntryPoint} | HOOK
    for r in rel:
        if not intext(r) and intext(rd(r)): funcs.add(rd(r))
    todo = list(funcs); 
    while todo:
        f = todo.pop()
        for i in explore(f, funcs).values():
            c = []
            if i.m == 'call' and i.op[0].type == X.X86_OP_IMM: c.append(i.op[0].imm & 0xffffffff)
            if i.rimm:
                for o in i.op:
                    if o.type == X.X86_OP_IMM and intext(o.imm & 0xffffffff): c.append(o.imm & 0xffffffff)
            for t in c:
                if intext(t) and t not in funcs: funcs.add(t); todo.append(t)
    return funcs
funcs = discover(); 
while True:                       # tabstart waechst -> Tabellen kuerzer -> erneut bis stabil
    n = len(tabstart), len(funcs); funcs = discover()
    if n == (len(tabstart), len(funcs)): break

# ---------------------------------------------------------------- Flags
CF, PF, ZF, SF, OF = 1, 2, 4, 8, 16
ALL = 31
CC = {'o': OF, 'no': OF, 'b': CF, 'ae': CF, 'e': ZF, 'ne': ZF, 'be': CF | ZF, 'a': CF | ZF, 's': SF, 'ns': SF,
      'p': PF, 'np': PF, 'l': SF | OF, 'ge': SF | OF, 'le': ZF | SF | OF, 'g': ZF | SF | OF}
GEN = {'o': 'of', 'no': '!of', 'b': 'cf', 'ae': '!cf', 'e': 'zf', 'ne': '!zf', 'be': '(cf|zf)', 'a': '!(cf|zf)',
       's': 'sf', 'ns': '!sf', 'p': 'pf', 'np': '!pf', 'l': '(sf!=of)', 'ge': '(sf==of)', 'le': '(zf|(sf!=of))', 'g': '!(zf|(sf!=of))'}
def cc_of(i):
    m = i.m
    for p in ('cmov', 'set', 'j'):
        if m.startswith(p) and m[len(p):] in CC: return m[len(p):]
    return None
SHIFT = {'shl', 'sal', 'shr', 'sar'}
LOGIC = {'and', 'or', 'xor', 'test'}
def isx(o): return o.type == X.X86_OP_REG and X.X86_REG_XMM0 <= o.reg <= X.X86_REG_XMM7
def fl_write(i):
    m = i.m
    if m in ('add', 'sub', 'cmp', 'adc', 'sbb', 'neg', 'comiss', 'ucomiss', 'comisd', 'ucomisd', 'sahf', 'cmpxchg') or m in LOGIC: return ALL
    if m in ('imul', 'mul', 'div', 'idiv'): return ALL
    if m in ('inc', 'dec'): return ALL & ~CF
    if m in SHIFT: return ALL if i.op[1].type == X.X86_OP_IMM and i.op[1].imm & 31 else 0
    if m in ('rol', 'ror'): return 0
    if m == 'call': return ALL
    return 0
def fl_read(i):
    c = cc_of(i)
    if c: return CC[c]
    if i.m in ('adc', 'sbb'): return CF
    if i.m == 'lahf': return CF | PF | ZF | SF
    if i.m in SHIFT and i.op[1].type != X.X86_OP_IMM: return 0
    return 0

R32 = ['eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi']
REG = {}
for k, n in enumerate(R32):
    REG[getattr(X, 'X86_REG_' + n.upper())] = (n, 4, 0)
    REG[getattr(X, 'X86_REG_' + n[1:].upper())] = (n, 2, 0)
for k, n in enumerate('ACDB'):
    REG[getattr(X, 'X86_REG_%sL' % n)] = (R32[k], 1, 0); REG[getattr(X, 'X86_REG_%sH' % n)] = (R32[k], 1, 8)
UT = {1: 'u8', 2: 'u16', 4: 'u32'}; ST = {1: 's8', 2: 's16', 4: 's32'}
class Unsup(Exception): pass

def fuse(setter, cc):
    """Bedingung direkt aus dem flag-setzenden Befehl (oder None)"""
    m = setter.m; t = '%x' % setter.a; sz = setter.op[0].size
    a, b, r = 'a_' + t, 'b_' + t, 'r_' + t; S, U = '(%s)' % ST.get(sz, 's32'), '(%s)' % UT.get(sz, 'u32')
    if m in ('cmp', 'sub'):
        d = {'e': '%s==%s', 'ne': '%s!=%s', 'b': '%s<%s', 'ae': '%s>=%s', 'be': '%s<=%s', 'a': '%s>%s'}
        if cc in d: return '(' + d[cc] % (a, b) + ')', 'ab'
        d = {'l': '<', 'ge': '>=', 'le': '<=', 'g': '>'}
        if cc in d: return '(%s%s%s%s%s)' % (S, a, d[cc], S, b), 'ab'
        if cc in 's': return '(%s(%s-%s)<0)' % (S, a, b), 'ab'
        if cc == 'ns': return '(%s(%s-%s)>=0)' % (S, a, b), 'ab'
        return None
    if m in LOGIC:
        d = {'e': r + '==0', 'ne': r + '!=0', 'b': '0', 'ae': '1', 'be': r + '==0', 'a': r + '!=0', 's': S + r + '<0', 'ns': S + r + '>=0',
             'l': S + r + '<0', 'ge': S + r + '>=0', 'le': S + r + '<=0', 'g': S + r + '>0', 'p': 'PAR(%s)' % r, 'np': '!PAR(%s)' % r, 'o': '0', 'no': '1'}
        return '(' + d[cc] + ')', 'r'
    if m in ('add', 'inc', 'dec', 'neg', 'adc', 'sbb') or (m in SHIFT and fl_write(setter)):
        d = {'e': r + '==0', 'ne': r + '!=0', 's': S + r + '<0', 'ns': S + r + '>=0'}
        if cc in d: return '(' + d[cc] + ')', 'r'
    return None

class Fn:
    def __init__(s, entry):
        s.e = entry; s.ins = explore(entry, funcs); s.used = set(); s.wr = set(); s.tmp = {}; s.unsup = []
    def analyze(s):
        L = sorted(s.ins); s.order = L
        succ = {}
        for a in L:
            i = s.ins[a]; q = []
            if i.m == 'jmp':
                t = is_jt(i)
                if t: q = table(t)
                elif i.op[0].type == X.X86_OP_IMM: q = [i.op[0].imm & 0xffffffff]
            elif i.m in STOP or (i.m == 'int' and i.op[0].imm == 0x29): q = []
            else:
                q = [i.n]
                if i.m[0] == 'j' or i.m.startswith('loop'): q.append(i.op[0].imm & 0xffffffff)
            succ[a] = [t for t in q if t in s.ins and (t == s.e or t not in funcs)]
        pred = collections.defaultdict(set)
        for a in L:
            for t in succ[a]: pred[t].add(a)
        if BLK: s.post = {i.n for i in s.ins.values() if i.m == 'call' and i.n in s.ins}
        s.nostart = set()
        s.labels = {s.e} | {t for a in L for t in succ[a] if t != s.ins[a].n or s.ins[a].m == 'jmp'}
        # Bedingungen mit ihrem Setter verschmelzen
        s.fused = {}; s.need = collections.defaultdict(set)
        for a in L:
            i = s.ins[a]; c = cc_of(i)
            if not c: continue
            p = a; hop = 0; path = []
            while hop < 60:
                if p == s.e or len(pred[p]) != 1: p = None; break
                path.append(p); p = next(iter(pred[p])); hop += 1
                if fl_write(s.ins[p]) & CC[c] or (s.ins[p].m in SHIFT and s.ins[p].op[1].type != X.X86_OP_IMM): break
            else: p = None
            if p is None or s.ins[p].m == 'call': continue
            f = fuse(s.ins[p], c)
            if f: s.nostart.update(path); s.fused[a] = f[0]; s.need[p] |= set(f[1])
        # Lebendigkeit der uebrigen Flags
        live = {a: 0 for a in L}; ch = True; s.liveout = {}
        while ch:
            ch = False
            for a in reversed(L):
                o = 0
                for t in succ[a]: o |= live[t]
                i = s.ins[a]; s.liveout[a] = o
                n = (o & ~fl_write(i)) | (0 if a in s.fused else fl_read(i))
                if n != live[a]: live[a] = n; ch = True
        s.nostart |= {a for a in L if live[a]}
    # ---- Operanden
    def reg(s, n, w=False):
        s.used.add(n)
        if w: s.wr.add(n)
        return n
    def ea(s, i, o):
        m = o.mem; t = []
        if m.base: t.append(s.reg(REG[m.base][0]))
        if m.index: t.append(s.reg(REG[m.index][0]) + ('*%d' % m.scale if m.scale > 1 else ''))
        d = m.disp & 0xffffffff
        if i.rdisp: t.append('IMG+0x%xu' % (d - B))
        elif d or not t: t.append('0x%xu' % d)
        if i.seg == 0x64: t.append('cpu.fs')
        elif i.seg == 0x65: raise Unsup('gs')
        return '+'.join(t)
    def get(s, i, o, sz=None):
        if o.type == X.X86_OP_REG:
            if o.reg not in REG: raise Unsup('reg ' + i.txt)
            n, z, sh = REG[o.reg]; s.reg(n)
            return n if z == 4 else '(%s)(%s%s)' % (UT[z], n, '>>8' if sh else '')
        if o.type == X.X86_OP_IMM:
            v = o.imm & 0xffffffff
            if i.a in IMMVAR and not BLK and '--ohne-haken' not in sys.argv: return '(%s)' % IMMVAR[i.a]
            if i.rimm: return '(IMG+0x%xu)' % (v - B)
            z = sz or o.size
            return '0x%xu' % (v & ((1 << (8 * z)) - 1) if z < 4 else v)
        return 'M%d(%s)' % (o.size * 8, s.ea(i, o))
    def put(s, i, o, v):
        if o.type == X.X86_OP_REG:
            n, z, sh = REG[o.reg]; s.reg(n, True)
            if z == 4: return '%s=%s;' % (n, v)
            if z == 2: return '%s=(%s&0xffff0000u)|(u16)(%s);' % (n, n, v)
            if sh: return '%s=(%s&0xffff00ffu)|((u32)(u8)(%s)<<8);' % (n, n, v)
            return '%s=(%s&0xffffff00u)|(u8)(%s);' % (n, n, v)
        return 'M%d(%s)=%s;' % (o.size * 8, s.ea(i, o), v)
    def cond(s, i): return s.fused.get(i.a) or GEN[cc_of(i)]
    def save(s): return '\x01'      # Platzhalter: Register -> cpu
    def load(s): return '\x02'
    def goto(s, t, frm):
        if BLK and t in funcs: return s.stop(t)
        if t in s.ins and (t == s.e or t not in funcs): return 'goto L_%x;' % t
        if t in funcs: return '{%sf_%x();return;}' % (s.save(), t)
        return 'z_trap(0x%x,"Sprung ins Leere");' % frm
    def stop(s, a): return '{\x03z_stop(0x%x);return;}' % a
    def T(s, k, i, ty='u32'):
        n = '%s_%x' % (k, i.a); s.tmp[n] = ty; return n
    def flags(s, i, w):
        """w: dict Flag->Ausdruck; nur lebende ausgeben"""
        lv = s.liveout[i.a]; r = ''
        for f, n in ((CF, 'cf'), (PF, 'pf'), (ZF, 'zf'), (SF, 'sf'), (OF, 'of')):
            if lv & f and f in w:
                if w[f] is None: raise Unsup('Flag %s bei %s' % (n, i.txt))
                s.tmp[n] = 'u32'; r += '%s=%s;' % (n, w[f])
        return r
    def xr(s, o, f): return 'cpu.x[%d].%s' % (o.reg - X.X86_REG_XMM0, f)
    def xsrc(s, i, o, k):   # k: 'f','d','X'
        if isx(o): return 'cpu.x[%d]' % (o.reg - X.X86_REG_XMM0) + {'f': '.f[0]', 'd': '.d[0]', 'X': ''}[k]
        return {'f': 'MF(%s)', 'd': 'MD(%s)', 'X': 'MX(%s)'}[k] % s.ea(i, o)

    def emit(s, i):
        m = i.m; op = i.op; g = s.get; a = i.a
        sz = op[0].size if op else 0
        c = cc_of(i)
        sse = any(isx(o) for o in op) or m.startswith('cvtt')
        if sse: return s.emit_sse(i)
        if m == 'nop': return ''
        if m == 'mov':
            if any(o.type == X.X86_OP_REG and o.reg not in REG for o in op): raise Unsup(i.txt)
            return s.put(i, op[0], g(i, op[1], sz))
        if m == 'movzx': return s.put(i, op[0], g(i, op[1]))
        if m == 'movsx': return s.put(i, op[0], '(%s)(%s)(%s)' % (UT[sz], ST[sz], '(%s)%s' % (ST[op[1].size], g(i, op[1]))))
        if m == 'lea': return s.put(i, op[0], s.ea(i, op[1]))
        if m == 'push':
            if op[0].size != 4 and op[0].type != X.X86_OP_IMM: raise Unsup(i.txt)
            t = s.T('t', i); s.reg('esp', True)
            return '%s=%s;esp-=4;M32(esp)=%s;' % (t, g(i, op[0], 4), t)
        if m == 'pop':
            if sz != 4: raise Unsup(i.txt)
            t = s.T('t', i); s.reg('esp', True)
            return '%s=M32(esp);esp+=4;%s' % (t, s.put(i, op[0], t))
        if m == 'leave':
            s.reg('esp', True); s.reg('ebp', True)
            return 'esp=ebp;ebp=M32(esp);esp+=4;'
        if m == 'call':
            s.reg('esp', True); ra = 'esp-=4;RA(0x%x);' % (i.n - B)
            if op[0].type == X.X86_OP_IMM:
                t = op[0].imm & 0xffffffff
                if t not in funcs: raise Unsup('call ' + hex(t))
                return ra + s.save() + 'f_%x();' % t + s.load()
            if op[0].type == X.X86_OP_MEM and not op[0].mem.base and not op[0].mem.index and (op[0].mem.disp & 0xffffffff) in iat:
                k, d, n = iat[op[0].mem.disp & 0xffffffff]
                return ra + s.save() + 'IMP(%d,%s);' % (k, cident(n)) + s.load()
            t = s.T('t', i)
            return '%s=%s;' % (t, g(i, op[0])) + ra + s.save() + 'z_call_ind(%s);' % t + s.load()
        if m == 'jmp':
            if op[0].type == X.X86_OP_IMM: return s.goto(op[0].imm & 0xffffffff, a)
            t = is_jt(i)
            if t:
                r = 'switch(%s){' % s.reg(REG[op[0].mem.index][0])
                for k, v in enumerate(table(t)): r += 'case %d:%s' % (k, s.goto(v, a))
                return r + 'default:z_trap(0x%x,"Sprungtabelle");}' % a
            if op[0].type == X.X86_OP_MEM and (op[0].mem.disp & 0xffffffff) in iat and not op[0].mem.base:
                k, d, n = iat[op[0].mem.disp & 0xffffffff]
                return s.save() + 'IMP(%d,%s);return;' % (k, cident(n))
            t = s.T('t', i)
            return '%s=%s;' % (t, g(i, op[0])) + s.save() + 'z_call_ind(%s);return;' % t
        if m == 'ret':
            s.reg('esp', True)
            return 'esp+=%d;' % (4 + (op[0].imm if op else 0)) + s.save() + 'return;'
        if m in ('int3', 'hlt', 'ud2') or m == 'int': return 'z_trap(0x%x,"%s");' % (a, m)
        if c:
            e = s.cond(i)
            if m[0] == 'j': return 'if(%s)%s' % (e, s.goto(op[0].imm & 0xffffffff, a))
            if m.startswith('set'): return s.put(i, op[0], e)
            if op[1].type == X.X86_OP_MEM:           # cmov liest immer
                t = s.T('t', i); return '%s=%s;if(%s)%s' % (t, g(i, op[1]), e, s.put(i, op[0], t))
            return 'if(%s){%s}' % (e, s.put(i, op[0], g(i, op[1])))
        U = UT.get(sz); S = ST.get(sz); bits = sz * 8
        need = s.need.get(a, set())
        def res(expr, w, store=True):
            """Ergebnis in r_, Flags, zurueckschreiben"""
            r = s.T('r', i, U); w = {k: (v.replace('@', r) if v else v) for k, v in w.items()}
            return '%s=%s;' % (r, expr) + s.flags(i, w) + (s.put(i, op[0], r) if store else '')
        szp = {ZF: '@==0', SF: '(%s)@<0' % S if S else None, PF: 'PAR(@)'}
        if m in LOGIC:
            f = dict(szp); f[CF] = '0'; f[OF] = '0'
            if m == 'xor' and op[0].type == X.X86_OP_REG and op[1].type == X.X86_OP_REG and op[0].reg == op[1].reg: e = '0'
            else: e = '%s%s%s' % (g(i, op[0]), {'and': '&', 'test': '&', 'or': '|', 'xor': '^'}[m], g(i, op[1], sz))
            return res(e, f, m != 'test')
        if m in ('add', 'sub', 'cmp', 'adc', 'sbb'):
            A, Bn = s.T('a', i, U), s.T('b', i, U)
            r = '%s=%s;%s=%s;' % (A, g(i, op[0]), Bn, g(i, op[1], sz)); f = dict(szp)
            if m in ('add', 'adc'):
                cin = '+cf' if m == 'adc' else ''
                f[OF] = '(((%s^@)&(%s^@))>>%d)&1' % (A, Bn, bits - 1)
                if m == 'add': f[CF] = '@<%s' % A
                else:
                    ci = s.T('c', i); r += '%s=cf;' % ci; s.tmp['cf'] = 'u32'
                    f[CF] = '(u64)%s+%s+%s>>%d' % (A, Bn, ci, bits); cin = '+' + ci
                return r + res('%s+%s%s' % (A, Bn, cin), f)
            f[OF] = '(((%s^%s)&(%s^@))>>%d)&1' % (A, Bn, A, bits - 1); cin = ''
            if m == 'sbb':
                ci = s.T('c', i); r += '%s=cf;' % ci; s.tmp['cf'] = 'u32'
                f[CF] = '(u64)%s<(u64)%s+%s' % (A, Bn, ci); cin = '-' + ci
            else: f[CF] = '%s<%s' % (A, Bn)
            return r + res('%s-%s%s' % (A, Bn, cin), f, m != 'cmp')
        if m in ('inc', 'dec'):
            f = dict(szp); mx = 1 << (bits - 1)
            f[OF] = '@==0x%xu' % (mx if m == 'inc' else mx - 1)
            return res('%s%s1' % (g(i, op[0]), '+' if m == 'inc' else '-'), f)
        if m == 'neg':
            f = dict(szp); f[CF] = '@!=0'; f[OF] = '@==0x%xu' % (1 << (bits - 1))
            return res('0-%s' % g(i, op[0]), f)
        if m == 'not': return s.put(i, op[0], '~' + g(i, op[0]))
        if m in SHIFT:
            A = s.T('a', i, U); r = '%s=%s;' % (A, g(i, op[0]))
            if len(op) < 2 or op[1].type == X.X86_OP_IMM:
                n = (op[1].imm if len(op) > 1 else 1) & 31
                if not n: return ''
                f = dict(szp); f[OF] = None
                if m in ('shl', 'sal'):
                    if n >= bits: raise Unsup(i.txt)
                    f[CF] = '(%s>>%d)&1' % (A, bits - n)
                    if n == 1: f[OF] = '((@^%s)>>%d)&1' % (A, bits - 1)
                    return r + res('(u32)%s<<%d' % (A, n), f)
                f[CF] = '((%s)%s>>%d)&1' % (S if m == 'sar' else U, A, n - 1)
                if n == 1: f[OF] = '0' if m == 'sar' else '%s>>%d' % (A, bits - 1)
                return r + res('(%s)%s>>%d' % (S if m == 'sar' else U, A, n), f)
            if s.liveout[a]: raise Unsup('Flags nach ' + i.txt)
            n = '(%s&31)' % s.reg('ecx')
            if m in ('shl', 'sal'): return r + s.put(i, op[0], '(u32)((u64)%s<<%s)' % (A, n))
            return r + s.put(i, op[0], '(%s)((%s)%s>>%s)' % (U, S if m == 'sar' else U, A, n))
        if m in ('rol', 'ror') and op[1].type == X.X86_OP_IMM and not s.liveout[a]:
            n = op[1].imm % bits; n = n if m == 'rol' else bits - n
            A = s.T('a', i, U); return '%s=%s;' % (A, g(i, op[0])) + s.put(i, op[0], '(%s)((u32)%s<<%d|(u32)%s>>%d)' % (U, A, n, A, bits - n))
        if m == 'imul' and len(op) > 1:
            x, y = (op[1], op[2]) if len(op) == 3 else (op[0], op[1])
            if s.liveout[a] & (CF | OF): raise Unsup('imul-Flags')
            if s.liveout[a]: raise Unsup('imul-Flags')
            return s.put(i, op[0], '(u32)%s*%s' % (g(i, x), g(i, y, sz)))
        if m in ('imul', 'mul'):
            if s.liveout[a]: raise Unsup(m + '-Flags')
            s.reg('eax', True)
            if sz == 1:
                t = '(s16)(s8)' if m == 'imul' else '(u16)'
                q = '(s8)' if m == 'imul' else ''
                return 'eax=(eax&0xffff0000u)|(u16)(%s(u8)eax*%s%s);' % ('(s8)' if m == 'imul' else '', q, g(i, op[0]))
            s.reg('edx', True); t = s.T('q', i, 'u64')
            if sz == 2:
                k = ('(s16)', '(s16)') if m == 'imul' else ('(u16)', '')
                return '%s=(u32)(%seax*%s%s);eax=(eax&0xffff0000u)|(u16)%s;edx=(edx&0xffff0000u)|(u16)(%s>>16);' % (t, ('(s32)' if m == 'imul' else '(u32)') + k[0], k[1], g(i, op[0]), t, t)
            if m == 'imul': r = '%s=(u64)((s64)(s32)eax*(s32)%s);' % (t, g(i, op[0]))
            else: r = '%s=(u64)eax*%s;' % (t, g(i, op[0]))
            return r + 'eax=(u32)%s;edx=(u32)(%s>>32);' % (t, t)
        if m in ('idiv', 'div'):
            if s.liveout[a]: raise Unsup(m + '-Flags')
            s.reg('eax', True); s.reg('edx', True)
            if sz == 4: return 'z_%s(&eax,&edx,%s,0x%x);' % (m, g(i, op[0]), a)
            t = s.T('t', i); q = s.T('a', i)
            if sz == 2:
                if m == 'idiv': h = ('(u32)((s32)((edx<<16)|(u16)eax))', '(s16)', 's32', '(s16)')
                else: h = ('(edx<<16)|(u16)eax', '', 'u32', '(u16)')
                r = '%s=%s;%s=(u32)(s32)%s%s;' % (t, h[0], q, h[1], g(i, op[0]))
                r += 'if(!%s||(%s)((%s)%s/(%s)%s)!=(%s)((%s)%s/(%s)%s))z_trap(0x%x,"Division");' % (q, h[2], h[2], t, h[2], q, h[3][1:-1], h[2], t, h[2], q, a)
                return r + 'eax=(eax&0xffff0000u)|(u16)((%s)%s/(%s)%s);edx=(edx&0xffff0000u)|(u16)((%s)%s%%(%s)%s);' % ((h[2], t, h[2], q) * 2)
            sg = m == 'idiv'
            r = '%s=(u32)(%s)eax;%s=(u32)(s32)%s%s;' % (t, 's32)(s16' if sg else 'u16', q, '(s8)' if sg else '', g(i, op[0]))
            k = 's32' if sg else 'u32'
            r += 'if(!%s||(%s)%s/(%s)%s!=(%s)((%s)%s/(%s)%s))z_trap(0x%x,"Division");' % (q, k, t, k, q, 's8' if sg else 'u8', k, t, k, q, a)
            return r + 'eax=(eax&0xffff0000u)|(u8)((%s)%s/(%s)%s)|((u32)(u8)((%s)%s%%(%s)%s)<<8);' % ((k, t, k, q) * 2)
        if m == 'cdq': s.reg('eax'); s.reg('edx', True); return 'edx=(u32)((s32)eax>>31);'
        if m == 'cwde': s.reg('eax', True); return 'eax=(u32)(s32)(s16)eax;'
        if m == 'cbw': s.reg('eax', True); return 'eax=(eax&0xffff0000u)|(u16)(s16)(s8)eax;'
        if m == 'cwd': s.reg('eax'); s.reg('edx', True); return 'edx=(edx&0xffff0000u)|(u16)((s16)eax>>15);'
        if m == 'xchg':
            t = s.T('t', i); u = s.T('u', i)
            if op[0].type == X.X86_OP_MEM: return '%s=%s;%s=%s;' % (t, g(i, op[0]), u, g(i, op[1])) + s.put(i, op[0], u) + s.put(i, op[1], t)
            return '%s=%s;%s=%s;' % (t, g(i, op[0]), u, g(i, op[1])) + s.put(i, op[1], t) + s.put(i, op[0], u)
        if m == 'cmpxchg':
            if s.liveout[a] & ~ZF: raise Unsup(i.txt)
            t = s.T('t', i); s.reg('eax', True)
            return '%s=%s;if(%s==eax){%s%s}else{eax=%s;%s}' % (t, g(i, op[0]), t, s.put(i, op[0], g(i, op[1])), s.flags(i, {ZF: '1'}), t, s.flags(i, {ZF: '0'}))
        if m == 'lahf':
            for f in ('cf', 'pf', 'zf', 'sf'): s.tmp[f] = 'u32'
            s.reg('eax', True); return 'eax=(eax&0xffff00ffu)|((sf<<7|zf<<6|pf<<2|2|cf)<<8);'
        if m[:4] in ('movs', 'stos') and m[4:] in ('b', 'w', 'd'):
            z = {'b': 1, 'w': 2, 'd': 4}[m[4]]; n = z * 8; s.reg('edi', True)
            if m[:4] == 'movs': s.reg('esi', True); b = 'M%d(edi)=M%d(esi);esi+=%d;edi+=%d;' % (n, n, z, z)
            else: s.reg('eax'); b = 'M%d(edi)=(%s)eax;edi+=%d;' % (n, UT[z], z)
            if i.pre in (0xf2, 0xf3): s.reg('ecx', True); return 'while(ecx){%secx--;}' % b
            return b
        raise Unsup(i.txt)

    def emit_sse(s, i):
        m = i.m; op = i.op; d, o = op[0], op[1]
        if m.startswith('mov') and not isx(d):
            if m == 'movss': return 'M32(%s)=%s;' % (s.ea(i, d), s.xr(o, 'u[0]'))
            if m in ('movsd', 'movq', 'movlpd', 'movlps'): return 'M64(%s)=%s;' % (s.ea(i, d), s.xr(o, 'q[0]'))
            if m == 'movd': return s.put(i, d, s.xr(o, 'u[0]'))
            if m in ('movaps', 'movups', 'movapd', 'movupd', 'movdqa', 'movdqu'): return 'SX(%s,cpu.x[%d]);' % (s.ea(i, d), o.reg - X.X86_REG_XMM0)
            raise Unsup(i.txt)
        if m in ('cvttss2si', 'cvttsd2si'):
            k = 'f' if m == 'cvttss2si' else 'd'
            return s.put(i, d, 'cvtt_%s(%s)' % (k, s.xsrc(i, o, k)))
        D = 'cpu.x[%d]' % (d.reg - X.X86_REG_XMM0)
        if m == 'movss':
            if isx(o): return D + '.u[0]=%s;' % s.xr(o, 'u[0]')
            return D + '.u[0]=M32(%s);%s.u[1]=0;%s.q[1]=0;' % (s.ea(i, o), D, D)
        if m == 'movsd':
            if isx(o): return D + '.q[0]=%s;' % s.xr(o, 'q[0]')
            return D + '.q[0]=M64(%s);%s.q[1]=0;' % (s.ea(i, o), D)
        if m == 'movq': return D + '.q[0]=%s;%s.q[1]=0;' % (s.xr(o, 'q[0]') if isx(o) else 'M64(%s)' % s.ea(i, o), D)
        if m == 'movd': return D + '.u[0]=%s;%s.u[1]=0;%s.q[1]=0;' % (s.get(i, o), D, D)
        if m in ('movaps', 'movups', 'movapd', 'movupd', 'movdqa', 'movdqu'): return D + '=%s;' % s.xsrc(i, o, 'X')
        ar = {'add': '+', 'sub': '-', 'mul': '*', 'div': '/'}
        if m[:3] in ar and m[3:] == 'ss': return D + '.f[0]=%s.f[0]%s%s;' % (D, ar[m[:3]], s.xsrc(i, o, 'f'))
        if m[:3] in ar and m[3:] == 'sd': return D + '.d[0]=%s.d[0]%s%s;' % (D, ar[m[:3]], s.xsrc(i, o, 'd'))
        if m == 'sqrtss': return D + '.f[0]=sqrtf(%s);' % s.xsrc(i, o, 'f')
        if m == 'sqrtsd': return D + '.d[0]=sqrt(%s);' % s.xsrc(i, o, 'd')
        if m in ('xorps', 'xorpd', 'pxor', 'andps', 'andpd', 'pand', 'orps', 'orpd', 'por'):
            if 'xor' in m and isx(o) and o.reg == d.reg: return D + '.q[0]=0;%s.q[1]=0;' % D
            c = '^' if 'xor' in m else '&' if 'and' in m else '|'
            return '{X t=%s;%s.q[0]%s=t.q[0];%s.q[1]%s=t.q[1];}' % (s.xsrc(i, o, 'X'), D, c, D, c)
        if m == 'paddb': return '{X t=%s;z_paddb(&%s,&t);}' % (s.xsrc(i, o, 'X'), D)
        if m == 'cvtss2sd': return D + '.d[0]=%s;' % s.xsrc(i, o, 'f')
        if m == 'cvtsd2ss': return D + '.f[0]=(float)%s;' % s.xsrc(i, o, 'd')
        if m == 'cvtsi2ss': return D + '.f[0]=(float)(s32)%s;' % s.get(i, o)
        if m == 'cvtsi2sd': return D + '.d[0]=(s32)%s;' % s.get(i, o)
        lo = lambda: s.xsrc(i, o, 'X') if isx(o) else '{.q={M64(%s),0}}' % s.ea(i, o)
        if m == 'cvtdq2ps': return '{X t=%s;%s}' % (s.xsrc(i, o, 'X'), ''.join('%s.f[%d]=(float)t.i[%d];' % (D, k, k) for k in range(4)))
        if m == 'cvtdq2pd': return '{X t=%s;%s.d[0]=t.i[0];%s.d[1]=t.i[1];}' % (lo(), D, D)
        if m == 'cvtps2pd': return '{X t=%s;%s.d[0]=t.f[0];%s.d[1]=t.f[1];}' % (lo(), D, D)
        if m == 'cvtpd2ps': return '{X t=%s;%s.f[0]=(float)t.d[0];%s.f[1]=(float)t.d[1];%s.q[1]=0;}' % (s.xsrc(i, o, 'X'), D, D, D)
        if m == 'unpcklps': return '{X t=%s;%s.u[3]=t.u[1];%s.u[2]=%s.u[1];%s.u[1]=t.u[0];}' % (s.xsrc(i, o, 'X'), D, D, D, D)
        if m == 'unpcklpd': return '{X t=%s;%s.q[1]=t.q[0];}' % (s.xsrc(i, o, 'X'), D)
        if m in ('comiss', 'ucomiss', 'comisd', 'ucomisd'):
            k = 'f' if m[-2:] == 'ss' else 'd'
            n = 'x_%x' % i.a, 'y_%x' % i.a; ty = 'float' if k == 'f' else 'double'
            s.tmp[n[0]] = ty; s.tmp[n[1]] = ty
            return '%s=%s;%s=%s;' % (n[0], s.xsrc(i, d, k), n[1], s.xsrc(i, o, k)) + s.flags(i, {CF: '!(%s>=%s)' % n, ZF: '!(%s<%s||%s>%s)' % (n * 2), PF: '%s!=%s||%s!=%s' % (n[0], n[0], n[1], n[1]), SF: '0', OF: '0'})
        raise Unsup(i.txt)

    def code(s):
        s.analyze(); body = []
        if BLK: s.labels |= s.post | (GLAB & set(s.ins))
        L = s.order
        for k, a in enumerate(L):
            i = s.ins[a]
            try: t = s.stop(a) if BLK and (i.m in ('call', 'ret', 'int3', 'int') or (i.m == 'jmp' and i.op[0].type != X.X86_OP_IMM and not is_jt(i))) else s.emit(i)
            except Unsup as e:
                s.unsup.append((a, str(e))); t = 'z_trap(0x%x,"nicht uebersetzt");' % a
            if a in s.labels: t = 'L_%x:;' % a + ('if(z_budget--<=0)%s' % s.stop(a) if BLK else '') + t
            nofall = i.m in STOP or i.m in ('jmp', 'int')
            if not nofall and (k + 1 == len(L) or L[k + 1] != i.n): t += s.goto(i.n, a)
            body.append(t)
        u = [r for r in R32 if r in s.used]; w = [r for r in R32 if r in s.wr]
        sv = ''.join('cpu.%s=%s;' % (r, r) for r in w); ld = ''.join('%s=cpu.%s;' % (r, r) for r in u)
        sa = ''.join('cpu.%s=%s;' % (r, r) for r in u)
        o = 'void %s_%x(void){\n' % ('o' if s.e in HOOK and not BLK and '--ohne-haken' not in sys.argv else 'f', s.e)
        if u: o += 'u32 ' + ','.join('%s=cpu.%s' % (r, r) for r in u) + ';\n'
        by = collections.defaultdict(list)
        for n, ty in s.tmp.items(): by[ty].append(n + ('=0' if n in ('cf', 'pf', 'zf', 'sf', 'of') else ''))
        for ty, n in by.items(): o += '%s %s;\n' % (ty, ','.join(n))
        if BLK:
            s.starts = sorted(a for a in s.labels if a not in s.nostart)
            o += 'switch(z_start){' + ''.join('case 0x%x:goto L_%x;' % (a, a) for a in s.starts) + '}return;\n'
        elif s.order[0] != s.e: o += 'goto L_%x;\n' % s.e
        txt = '\n'.join(b for b in body if b).replace('\x01', sv).replace('\x02', ld).replace('\x03', sa)
        return o + txt + '\n}\n'

GLAB = set()    # Sprungziele aller Funktionen (gemeinsam genutzter Code braucht ueberall dieselben)
def main():
    if BLK:
        for e in funcs:
            fn = Fn(e); fn.analyze(); GLAB.update(fn.labels, fn.post)
    os.makedirs(OUT, exist_ok=True)
    for f in os.listdir(OUT):
        if f.startswith('z_') and f.endswith(('.c', '.h', '.inc')): os.remove(os.path.join(OUT, f))
    F = sorted(funcs); covered = set(); bad = []; files = []; cur = []; size = 0
    def flush():
        nonlocal cur, size
        if not cur: return
        n = 'z_%02d.c' % len(files); files.append(n)
        open(os.path.join(OUT, n), 'w').write('#include "z_rt.h"\n#include "z_funcs.h"\n' + '\n'.join(cur)); cur = []; size = 0
    nins = 0; stf = open(os.path.join(OUT, 'starts.inc'), 'w') if BLK else None; mark = {}
    for e in F:
        fn = Fn(e); t = fn.code(); nins += len(fn.ins)
        for i in fn.ins.values(): covered.update(range(i.a, i.n))
        bad += [(e, a, w) for a, w in fn.unsup]
        if BLK:
            for a in fn.starts: stf.write('{0x%x,f_%x},\n' % (a - B, e))
            for i in fn.ins.values():
                if i.m in ('call', 'ret', 'int3', 'int') or (i.m == 'jmp' and i.op[0].type != X.X86_OP_IMM and not is_jt(i)): mark[i.a] = mark.get(i.a, 0) | 2
            for a in fn.labels: mark[a] = mark.get(a, 0) | 1
            mark[e] = mark.get(e, 0) | 4
        cur.append(t); size += len(t)
        if size > 400000: flush()
    flush()
    if BLK: open(os.path.join(OUT, 'marks.inc'), 'w').write(''.join('{0x%x,%d},\n' % (a - B, v) for a, v in sorted(mark.items())))
    with open(os.path.join(OUT, 'z_funcs.h'), 'w') as h:
        h.write(''.join('void f_%x(void);\n' % e for e in F) + ''.join('void o_%x(void);\n' % e for e in sorted(HOOK)))
        h.write(''.join('void %s(void);\n' % n for n in sorted({cident(n) for _, _, n in imports})))
    with open(os.path.join(OUT, 'z_table.c'), 'w') as h:
        h.write('#include "z_rt.h"\n#include "z_funcs.h"\n#include "z_table.h"\n')
        h.write('const u32 z_nfuncs=%d;\nconst zfent z_functab[]={\n' % len(F) + ''.join('{0x%x,f_%x},\n' % (e - B, e) for e in F) + '};\n')
        h.write('const u32 z_nimports=%d;\nconst zimpent z_imptab[]={\n' % len(imports))
        for s, d, n in imports:
            h.write('{0x%x,"%s","%s",\n#ifndef ZTEST\n%s\n#else\n0\n#endif\n},\n' % (s - B, d, n, cident(n)))
        h.write('};\n')
    with open(os.path.join(OUT, 'z_table.h'), 'w') as h:
        h.write('typedef struct{u32 rva;zfn fn;}zfent;\ntypedef struct{u32 slot;const char*dll,*name;zfn fn;}zimpent;\n'
                'extern const u32 z_nfuncs,z_nimports;extern const zfent z_functab[];extern const zimpent z_imptab[];\n'
                '#define Z_TEXT_LO 0x%x\n#define Z_TEXT_HI 0x%x\n#define Z_IMAGE_SIZE 0x%x\n#define Z_ENTRY 0x%x\n#define Z_PREF_BASE 0x%x\n'
                % (T0 - B, T1 - B, len(img), pe.OPTIONAL_HEADER.AddressOfEntryPoint, B))
    tb = set()
    for t in tabstart: tb.update(range(t, t + 4 * len(table(t))))
    # Luecken ohne Fuellbytes; Byte-Tabellen (movzx r, byte [reg+tab]) sind Daten
    btab = {o.mem.disp & 0xffffffff for i in _cache.values() if i.rdisp for o in i.op if o.type == X.X86_OP_MEM and o.size == 1}
    gaps = []; a = T0
    while a < T1:
        if a in covered or a in tb: a += 1; continue
        b = a
        while b < T1 and b not in covered and b not in tb: b += 1
        g = img[a - B:b - B]
        for f in (b'\x8d\xa4\x24\0\0\0\0', b'\x8d\x9b\0\0\0\0', b'\x8d\x64\x24\0', b'\x8d\x49\0', b'\x8b\xff', b'\xeb\x03'): g = g.replace(f, b'')
        if any(c not in (0xcc, 0x90) for c in g) and not any(a <= x < b for x in btab): gaps.append((a, b - a))
        a = b
    print('Funktionen %d, Befehle %d, Dateien %d, Sprungtabellen %d' % (len(F), nins, len(files), len(tabstart)))
    print('Code erfasst: %d + Tabellen %d von %d Bytes; offene Luecken: %d (%d Bytes)' % (len(covered), len(tb), T1 - T0, len(gaps), sum(n for _, n in gaps)))
    with open(os.path.join(OUT, 'bericht.txt'), 'w') as h:
        for e, a, w in bad: h.write('nicht uebersetzt f_%x %x %s\n' % (e, a, w))
        for a, n in gaps: h.write('Luecke %x %d %s\n' % (a, n, img[a - B:a - B + min(n, 24)].hex()))
    print('nicht uebersetzt: %d' % len(bad))
main()
