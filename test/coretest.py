#!/usr/bin/env python3
"""Test of the Shell version (host/iconswapglow) with an independent icon reader.

  coretest.py                      made-up icons in a temporary directory
  coretest.py <disk> <glow>...     a COPY of <disk> with real collections
"""
import os, shutil, struct, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
PROG = os.path.join(HERE, '..', 'host', 'iconswapglow')
os.environ['ICONSWAPGLOW_DEFAULTS'] = '/nonexistent'            # not the ones of whoever runs this
def L(d, o): return struct.unpack('>I', d[o:o+4])[0]
def W(d, o): return struct.unpack('>H', d[o:o+2])[0]

def parse(d):
    """Everything in the icon that is not the picture, and the picture."""
    if d[:2] != b'\xe3\x10': return None
    o = 78; keep = {}; pic = {}
    keep['type'] = d[48]; keep['pos'] = d[58:66]; keep['stack'] = d[74:78]
    pic['size'] = d[12:18]
    if L(d, 66): keep['drawer'] = d[o:o+56]; o += 56
    for n, f in ((1, 22), (2, 26)):
        if L(d, f):
            l = 20 + ((W(d, o+4) + 15) // 16 * 2 * W(d, o+6) * W(d, o+8) if L(d, o+10) else 0)
            pic[n] = d[o:o+l]; o += l
    def s():
        nonlocal o
        l = L(d, o); r = d[o+4:o+4+l]; o += 4 + l; return r
    keep['deftool'] = s() if L(d, 50) else b''
    keep['tools'] = []
    if L(d, 54):
        n = L(d, o) // 4 - 1; o += 4
        keep['tools'] = [s() for _ in range(n)]
    f = d.find(b'FORM', o)
    pic['form'] = d[f:] if f >= 0 and d[f+8:f+12] == b'ICON' else b''
    if pic['form']: pic['form'] = pic['form'][:L(d, f+4) + 8]
    t = keep['tools']
    pic['new'] = [x for x in t if x[:4] in (b'IM1=', b'IM2=')]
    keep['tools'] = [x for x in t if x[:4] not in (b'IM1=', b'IM2=') and not x.startswith(b"*** DON'T")
                     and x != b' \0']
    if 'drawer' in keep: keep['d2'] = d[o:o+6] if d[47] == 1 and not (f == o) else b''
    if len(keep.get('d2', b'')) < 6: keep['d2'] = b''        # cut off: worth nothing
    return keep, pic

def face(d): f = d.find(b'FACE'); return (d[f+8] + 1, d[f+9] + 1) if f > 0 else None

def snap(root):
    r = {}
    for p, _, fs in os.walk(root):
        for f in fs:
            x = os.path.join(p, f)
            if not os.path.islink(x): r[os.path.relpath(x, root)] = open(x, 'rb').read()
    return r

def run(*a, env=None, rc=0):
    r = subprocess.run([PROG, *a], capture_output=True, env=dict(os.environ, **(env or {})))
    out = r.stdout.decode('latin-1')
    assert r.returncode == rc, (a, r.returncode, out[-600:], r.stderr[-300:])
    return out

ALL = ['DRAWERS', 'PROGRAMS', 'DOCUMENTS', 'DISKS']
def cycle(fix, glow, extra):
    froms = ['FROM=' + glow[0]] + (['FROM2=' + glow[1]] if len(glow) > 1 else [])
    before = snap(fix)
    forms = set()
    for g in glow: forms |= {parse(d)[1]['form'] for n, d in snap(g).items()
                             if n.lower().endswith('.info') and d[:2] == b'\xe3\x10'}
    run(fix, *froms, *extra, 'LIST')
    assert snap(fix) == before, 'LIST changed something'
    out = run(fix, *froms, *extra, 'REPLACE', 'QUIET')
    after = snap(fix)
    changed = [n for n in before if after.get(n) != before[n]]
    new = [n for n in after if n not in before]
    assert len(new) == 1 and new[0].startswith('IconSwapGlow.undo'), new
    assert set(before) <= set(after)
    for n in changed:
        a, b = parse(before[n]), parse(after[n])
        assert n.lower().endswith('.info')
        assert a[0] == b[0], (n, a[0], b[0])
        assert b[1]['form'] and b[1]['form'] in forms and b[1]['new'] == a[1]['new'], n        # only the GlowIcon is new
        if W(before[n], 12) > 8: assert [b[1].get(x) for x in ('size', 1, 2)] == [a[1].get(x) for x in ('size', 1, 2)], n
    print('  %-60s %4d changed' % (' '.join(extra), len(changed)), out.strip().splitlines()[-1])
    return before, len(changed)

def undo(fix, before):
    run(fix, 'UNDO')
    assert snap(fix) == before, 'undo is not exact'

def real(disk, glow):
    tmp = tempfile.mkdtemp()
    try:
        fix = os.path.join(tmp, 'disk')
        shutil.copytree(disk, fix, symlinks=True)
        for extra in (['DRAWERS'], ['DRAWERS', 'DEFAULTS'], ALL, ALL + ['DEFAULTS', 'NEWICONS']):
            b, n = cycle(fix, glow, extra); assert n
            undo(fix, b)
        # two runs on top of each other, taken back one by one
        b1, _ = cycle(fix, glow, ['DRAWERS']); b2, _ = cycle(fix, glow, ALL + ['DEFAULTS'])
        undo(fix, b2); undo(fix, b1)
    finally: shutil.rmtree(tmp)

# ---- made-up icons
def image(w, h, fill): 
    return struct.pack('>hhHHHIBBI', 0, 0, w, h, 2, 1, 3, 0, 0) + bytes([fill]) * ((w + 15) // 16 * 2 * h * 2)
def icon(typ, w=16, h=8, fill=0x55, tools=(), deftool=b'', glow=None, second=False, v2=True, x=11, y=22):
    dr = typ in (1, 2, 5)
    d = bytearray(78); d[0:4] = b'\xe3\x10\0\1'
    struct.pack_into('>HHHH', d, 12, w, h, 6 if second else 5, 1)
    struct.pack_into('>II', d, 22, 1, 1 if second else 0)
    d[47] = 1 if dr and v2 else 0; d[48] = typ
    struct.pack_into('>IIIIIII', d, 50, bool(deftool), bool(tools), x, y, dr, 0, 8192)
    d = bytes(d)
    if dr: d += bytes(range(56))
    d += image(w, h, fill)
    if second: d += image(w, h, fill ^ 0xFF)
    st = lambda s: struct.pack('>I', len(s) + 1) + s + b'\0'
    if deftool: d += st(deftool)
    if tools: d += struct.pack('>I', 4 * (len(tools) + 1)) + b''.join(st(t) for t in tools)
    if dr and v2: d += b'\0\0\0\2\0\1'
    if glow is not None:
        pal = bytes([glow, 1, 2, 250, 251, 252])
        pix = bytes(i % 2 for i in range(w * h))
        im = struct.pack('>BBBBBBHH', 0, 1, 3, 0, 0, 1, len(pix) - 1, len(pal) - 1) + pix + pal
        face = struct.pack('>BBBBH', w - 1, h - 1, 0, 0x11, 5)
        body = b'ICONFACE' + struct.pack('>I', 6) + face + b'IMAG' + struct.pack('>I', len(im)) + im + b'\0' * (len(im) & 1)
        d += b'FORM' + struct.pack('>I', len(body)) + body
    return d

def newicon(w, h, pal, pix, tag=b'IM1=', transp=True):
    """The tooltypes of a NewIcon: 7 bits a character, each line on its own."""
    depth = max(1, (len(pal) // 3 - 1).bit_length()); out = []
    def lines(vals, bits, head):
        per = 100 * 7 // bits                              # values in a line
        for i in range(0, len(vals), per):
            s = ''.join(format(v, '0%db' % bits) for v in vals[i:i + per]); s += '0' * (-len(s) % 7)
            c = [int(s[k:k + 7], 2) for k in range(0, len(s), 7)]
            out.append(tag + (head if not i else b'') + bytes(v + 0x20 if v < 0x50 else v + 0x51 for v in c))
    n = len(pal) // 3
    lines(pal, 8, bytes([0x42 if transp else 0x43, w + 0x21, h + 0x21, (n >> 6) + 0x21, (n & 63) + 0x21])); lines(pix, depth, b'')
    return out

def unglow(d):
    """The pictures of a GlowIcon: [(pixels, palette, transparent colour)]."""
    f = d.index(b'FORM'); end = f + 8 + L(d, f + 4); o = f + 12; r = []; assert end == len(d)
    def unpack(s, n, bits):
        v = int.from_bytes(s, 'big'); left = len(s) * 8; res = []
        def get(k):
            nonlocal left
            left -= k; assert left >= 0; return v >> left & (1 << k) - 1
        while len(res) < n:
            c = get(8)
            if c < 128: res += [get(bits) for _ in range(c + 1)]
            elif c > 128: res += [get(bits)] * (257 - c)
        assert len(res) == n and left < 8; return res
    while o < end:
        l = L(d, o + 4); b = d[o + 8:o + 8 + l]
        if d[o:o+4] == b'FACE': w, h = b[0] + 1, b[1] + 1; most = W(b, 4) + 1
        else:
            t, nc, fl, f1, f2, dep, n1, n2 = struct.unpack('>BBBBBBHH', b[:10]); assert f1 == f2 == 1 and l == 10 + n1 + 1 + n2 + 1
            assert (nc + 1) * 3 <= most
            r.append((unpack(b[10:11 + n1], w * h, dep), unpack(b[11 + n1:], (nc + 1) * 3, 8), t if fl & 1 else -1))
        o += 8 + l + (l & 1)
    return (w, h), r

def newicons():
    """NewIcons as the source: they become GlowIcons with exactly those pixels."""
    import random
    rnd = random.Random(5); tmp = tempfile.mkdtemp()
    try:
        ni, fx = os.path.join(tmp, 'ni'), os.path.join(tmp, 'fx'); os.makedirs(ni); os.makedirs(fx); want = {}
        for i, (w, h, n) in enumerate(((36, 40, 16), (1, 1, 2), (93, 93, 256), (46, 46, 5), (17, 9, 3), (52, 30, 32), (40, 40, 1))):
            pal = [rnd.randrange(256) for _ in range(n * 3)]; pics = []; tools = [b' ', b"*** DON'T EDIT THE FOLLOWING LINES!! ***"]
            for k in range(1 + i % 2):
                pix = []
                while len(pix) < w * h: pix += [rnd.randrange(n)] * rnd.choice((1, 1, 2, 3, 40, 300))
                pix = pix[:w * h]; pics.append((pix, pal, 0 if i != 3 else -1)); tools += newicon(w, h, pal, pix, b'IM%d=' % (k + 1), i != 3)
            open(os.path.join(ni, 'N%d.info' % i), 'wb').write(icon(3, tools=[b'SECRET=1'] + tools, deftool=b'x')); want[i] = ((w, h), pics)
            open(os.path.join(fx, 'N%d.info' % i), 'wb').write(icon(3, 20, 12, fill=0x33, tools=[b'MINE=1'], x=i))
        open(os.path.join(ni, 'Bad.info'), 'wb').write(icon(3, tools=[b'IM1=C1)!!abc'])); open(os.path.join(fx, 'Bad.info'), 'wb').write(icon(3))
        b = snap(fx); run(fx, 'FROM=' + ni, 'PROGRAMS', 'REPLACE', rc=10); z = snap(fx); assert z['Bad.info'] == b['Bad.info']
        for i in want:
            n = 'N%d.info' % i; f = z[n].index(b'FORM'); assert z[n][:f] == b[n], n            # all else as it was
            assert unglow(z[n]) == want[i], n
        undo(fx, b)
        assert 'No GlowIcons' in run(ni, 'EXPORT=' + os.path.join(tmp, 'pk'), rc=10) or not os.path.exists(os.path.join(tmp, 'pk'))     # a pack is of GlowIcons
    finally: shutil.rmtree(tmp)

def synthetic():
    tmp = tempfile.mkdtemp()
    fix, g = os.path.join(tmp, 'fix'), os.path.join(tmp, 'glow')
    def put(root, name, data):
        p = os.path.join(root, name); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(data)
    try:
        put(g, 'Tools.info', icon(2, 40, 40, glow=1)); put(g, 'Sys/def_drawer.info', icon(2, 41, 41, glow=2, second=True))
        put(g, 'Sys/def_tool.info', icon(3, 30, 30, glow=3)); put(g, 'Edit.info', icon(3, 31, 31, glow=4))
        put(g, 'Tools/Commodities.info', icon(2, 32, 32, glow=5)); put(g, 'Old/Plain.info', icon(2))
        put(fix, 'Tools.info', icon(2)); put(fix, 'Tools/COMMODITIES.info', icon(2, v2=False))
        put(fix, 'My Stuff.info', icon(2, second=True)); put(fix, 'Tools/Edit.info', icon(3, tools=[b'DONOTWAIT', b'(X=1)']))
        put(fix, 'Tools/Edit2.info', icon(2)); put(fix, 'Already.info', icon(2, glow=9))
        put(fix, 'NI.info', icon(3, tools=[b'KEEP=1', b' ', b"*** DON'T EDIT THE FOLLOWING LINES!! ***", b'IM1=C1)!!abc']))
        put(fix, 'Text.info', icon(4, deftool=b'SYS:Utilities/More', tools=[b' ', b'A']))
        put(fix, 'png.info', b'\x89PNG' + bytes(200)); put(fix, 'cut.info', icon(2)[:120]); put(fix, 'empty.info', b'')
        good = icon(2)
        for i in range(0, len(good), 7): put(fix, 'bad/t%d.info' % i, good[:i])
        for i in range(12, 140): put(fix, 'bad/f%d.info' % i, good[:i] + b'\xff' + good[i+1:])
        argb = icon(2) + b'FORM\0\0\0\x1aICONFACE\0\0\0\6\x0f\x07\0\x11\0\0ARGB\0\0\0\0'
        put(fix, 'Argb.info', argb); put(g, 'Tools2.info', argb); put(fix, 'Tools2.info', icon(2))
        put(fix, 'Hollow.info', argb[:-8].replace(b'\x1aICON', b'\x12ICON'))
        for extra, want in ((['DRAWERS'], None), (['DRAWERS', 'DEFAULTS'], None), (ALL + ['DEFAULTS', 'NEWICONS'], None)):
            b, n = cycle(fix, [g], extra); undo(fix, b)
        o = run(fix, 'FROM=' + g, 'DEFAULTS')
        assert 'Argb' not in o and '[x] Hollow.info' in o and [l for l in o.split('\n') if 'Tools2' in l][0].endswith('default icon')
        assert '[x] My Stuff.info' in o and 'default icon' in o and 'Edit.info' not in o
        b, _ = cycle(fix, [g], ALL + ['DEFAULTS', 'NEWICONS'])
        a = snap(fix)
        ni = parse(a['NI.info'])[0]['tools']; assert ni == [b'KEEP=1\0'], ni
        assert a['Text.info'] == b['Text.info']                       # nothing to give a document
        assert face(a['Tools/COMMODITIES.info']) == (32, 32)
        # the user's default icons: alone, and before the collection's.  A program icon is good enough for a drawer.
        c2 = snap(fix); undo(fix, b); defs = {'ICONSWAPGLOW_DEFAULTS': os.path.join(tmp, 'defs')}
        assert 'No default icon' in run(fix, 'DEFAULTS', env=defs, rc=10)
        put(defs['ICONSWAPGLOW_DEFAULTS'], 'def_drawer.info', icon(2)); run(fix, 'DEFAULTS', env=defs, rc=10)     # not a GlowIcon
        put(defs['ICONSWAPGLOW_DEFAULTS'], 'def_drawer.info', icon(3, 50, 50, glow=7))
        for a1 in ([], ['FROM=' + g]):
            run(fix, *a1, 'DEFAULTS', 'REPLACE', env=defs); z = snap(fix)
            assert face(z['My Stuff.info']) == (50, 50) and z['Text.info'] == b['Text.info']
            assert face(z['Tools.info']) == ((40, 40) if a1 else (50, 50))
            undo(fix, b)
        run(fix, 'FROM=' + g, *ALL, 'DEFAULTS', 'NEWICONS', 'REPLACE'); assert snap(fix) == c2
        # a pack: GlowIcons only, no settings, the user's default first, never into something that is there
        src = os.path.join(tmp, 'src'); pack = os.path.join(tmp, 'pack')
        put(src, 'A/Ed.info', icon(3, 30, 30, glow=3, tools=[b'PASSWORD=x'], deftool=b'Work:Secret', second=True)); put(src, 'A/Ed', b'program')
        put(src, 'B/Ed.info', icon(3, 30, 30, glow=3)); put(src, 'A/Doc.info', icon(4, 20, 20, glow=5)); put(src, 'B/Doc.info', icon(4, 20, 20, glow=5))
        put(src, 'C/Doc.info', icon(4, 20, 20, glow=6)); put(src, 'Dr.info', icon(2, 21, 21, glow=8)); put(src, 'Plain.info', icon(2))
        put(src, 'S/def_drawer.info', icon(2, 40, 40, glow=9)); put(src, 'S/def_tool.info', icon(3, 40, 40, glow=9)); s0 = snap(src)
        assert '8 GlowIcons' in run(src, 'EXPORT=' + pack, env=defs); z = snap(pack); lst = z.pop('IconSwapGlow.list')
        eds = [n for n in z if n.endswith('Ed.info')]; assert len(eds) == 1 and len(z) == 8, sorted(z)
        assert {n for n in z if n not in eds} == {'A/Doc.info', 'B/Doc.info', 'C/Doc.info', 'Dr.info', 'S/def_tool.info', 'S/def_drawer.info', 'def_drawer.info'}
        assert lst.count(b'\n') == 1 + 8 and lst.count(b':') == 1, lst
        for n, d in z.items():
            k, p2 = parse(d); assert b'PASSWORD' not in d and b'Secret' not in d and not k['tools'] and not k['deftool'] and p2['form'], n
            assert k['pos'] == bytes([128, 0, 0, 0] * 2) and (k['type'] != 2 or k['drawer'] and k['d2'] == bytes(6)), (n, k)
        k, p2 = parse(z['def_drawer.info']); assert k['type'] == 2 and p2['size'][:4] == struct.pack('>HH', 50, 50)
        run(src, 'EXPORT=' + pack, env=defs); assert snap(os.path.join(pack, 'IconPack')) == {**z, 'IconSwapGlow.list': lst} and all(snap(pack)[n] == z[n] for n in z)
        run(src, 'EXPORT=' + pack); assert os.path.isdir(os.path.join(pack, 'IconPack2')) and snap(src) == s0
        run(src + '/B/Nothing', 'EXPORT=' + pack, rc=10); run(src, 'EXPORT=/nonexistent/a/b', rc=10)
        # GlowIcons with only a dot as planar picture
        def dot(typ, glow, **k):                                # a 40x40 GlowIcon, 4x4 planar
            big, o = icon(typ, 40, 40, glow=glow, **k), icon(typ, 4, 4, fill=0, **k); return o + big[big.index(b'FORM'):]
        pl = os.path.join(tmp, 'pl'); gd = os.path.join(tmp, 'gd'); olds = os.path.join(tmp, 'olds')
        put(gd, 'Tool.info', dot(3, 7)); put(pl, 'Tool.info', icon(3, 20, 12, fill=0x33, second=True, tools=[b'A=1'])); o0 = open(os.path.join(pl, 'Tool.info'), 'rb').read()
        run(pl, 'FROM=' + gd, *ALL, 'REPLACE'); k, p2 = parse(snap(pl)['Tool.info']); k0, p0 = parse(o0)       # keeps the old one
        assert k == k0 and p2['form'] == parse(dot(3, 7))[1]['form'] and [p2[x] for x in ('size', 1, 2)] == [p0[x] for x in ('size', 1, 2)]
        run(pl, 'UNDO'); assert snap(pl)['Tool.info'] == o0
        put(pl, 'Tool.info', dot(3, 7, tools=[b'B=2'])); put(pl, 'X/Dr.info', dot(2, 8)); put(pl, 'Fine.info', icon(3, 40, 40, glow=1)); put(pl, 'Old.info', icon(3))
        put(olds, 'Tool.info', icon(3, 21, 13, fill=0x33)); put(olds, 'X/Dr.info', icon(3, 22, 14)); b1 = snap(pl)      # Dr: other kind, so made
        assert '2 GlowIcons' in run(pl, 'PLANAR', 'FROM=' + olds); z = snap(pl)
        assert z['Fine.info'] == b1['Fine.info'] and z['Old.info'] == b1['Old.info']
        k, p2 = parse(z['Tool.info']); q = parse(icon(3, 21, 13, fill=0x33))[1]; assert p2[1] == q[1] and p2['size'] == q['size'] and k['tools'] == [b'B=2\0']
        k, p2 = parse(z['X/Dr.info']); assert p2['size'][:4] == struct.pack('>HH', 40, 40) and len(p2[1]) == 20 + 2 * 6 * 40 and any(p2[1][20:]) and 2 not in p2
        for n in ('Tool.info', 'X/Dr.info'): assert parse(z[n])[1]['form'] == parse(b1[n])[1]['form'] and parse(z[n])[0] == parse(b1[n])[0]
        assert '0 GlowIcons' in run(pl, 'PLANAR')
        d = bytearray(z['Tool.info']); d[58:66] = struct.pack('>II', 7, 8); open(os.path.join(pl, 'Tool.info'), 'wb').write(d)     # moved since
        run(pl, 'UNDO'); d = bytearray(b1['Tool.info']); d[58:66] = struct.pack('>II', 7, 8); assert snap(pl) == {**b1, 'Tool.info': bytes(d)}
        # the GlowIcon taken out: plain icons stay, settings too; dots get a picture; the user's defaults are not touched
        rg = os.path.join(tmp, 'rg'); big = icon(3, 30, 20, glow=3, second=True, tools=[b'A=1'], deftool=b'SYS:X')
        put(rg, 'Full.info', big); put(rg, 'D/Dot.info', dot(2, 7)); put(rg, 'Old.info', icon(3)); put(rg, 'Argb.info', argb); put(rg, 'png.info', b'\x89PNG' + bytes(200))
        put(rg, 'Doc.info', icon(4, 20, 20, glow=2)); put(rg, 'Disk.info', icon(1, 20, 20, glow=2))
        ni = [b'K=1', b' ', b"*** DON'T EDIT THE FOLLOWING LINES!! ***", b'IM1=C1)!!abc']; put(rg, 'Both.info', icon(3, 20, 20, glow=2, tools=ni))
        broken = dot(3, 7); i = broken.index(b'IMAG'); put(rg, 'Broken.info', broken[:i + 13] + b'\0' + broken[i + 14:])     # dot, and no way to make a picture
        for n in ('P/IconSwapGlow/def_tool.info', 'P/IconSwapGlow/Other.info', 'NotIconSwapGlow/def_tool.info'): put(rg, n, icon(3, 20, 20, glow=2))
        b2 = snap(rg); gone = {'Full.info', 'D/Dot.info', 'Doc.info', 'Disk.info', 'Both.info', 'P/IconSwapGlow/Other.info', 'NotIconSwapGlow/def_tool.info'}
        for bad in ('LIST', 'REPLACE', 'UNDO', 'PLANAR'): run(rg, 'REMOVEGLOW', bad, rc=10); assert snap(rg) == b2
        assert 'from 7 icons' in run(rg, 'REMOVEGLOW', 'CONVERT', rc=10); z = snap(rg)
        assert {n for n in b2 if z[n] != b2[n]} == gone and set(z) - set(b2) == {'IconSwapGlow.undo1'}
        for n in gone: assert parse(z[n])[0] == parse(b2[n])[0] and b'FORM' not in z[n], n
        assert z['Full.info'] == big[:big.index(b'FORM')] and z['Both.info'] == icon(3, 20, 20, tools=ni)
        assert parse(z['D/Dot.info'])[1]['size'][:4] == struct.pack('>HH', 40, 40)
        run(rg, 'UNDO'); assert snap(rg) == b2; os.remove(os.path.join(rg, 'Broken.info')); del b2['Broken.info']
        # a dot gets the plain default icon of its kind, or is left alone with SKIP; everything else is the same
        for i, t in enumerate((1, 3, 4, 5)): put(rg, 'K/%d.info' % t, dot(t, 7, tools=[b'T=1'], x=t))
        put(rg, 'P/IconSwapGlow/Plain/def_tool.info', icon(3, 20, 20, glow=2)); b2 = snap(rg); sizes = {1: (44, 26), 2: (52, 20), 3: (48, 24), 4: (36, 26), 5: (40, 26)}
        dots = {'D/Dot.info': 2, **{'K/%d.info' % t: t for t in (1, 3, 4, 5)}}; pixels = set()
        for bad in (['CONVERT', 'SKIP'],): run(rg, 'REMOVEGLOW', *bad, rc=10); assert snap(rg) == b2
        for bad in ('CONVERT', 'SKIP'): run(rg, 'PLANAR', bad, rc=10); assert snap(rg) == b2
        out = run(rg, 'REMOVEGLOW'); z = snap(rg); assert 'from 11 icons' in out and 'skipped' not in out
        assert {n for n in b2 if z[n] != b2[n]} == gone | set(dots) and z['Full.info'] == big[:big.index(b'FORM')]
        for n, t in dots.items():
            k, p2 = parse(z[n]); assert k == parse(b2[n])[0] and not p2['form'] and p2['size'] == struct.pack('>HHH', *sizes[t], 4) and any(p2[1][20:]) and 2 not in p2, n
            assert len(p2[1]) == 20 + 4 * ((sizes[t][0] + 15) // 16) * sizes[t][1]; pixels.add(p2[1])
        assert len(pixels) == 5; run(rg, 'UNDO'); assert snap(rg) == b2
        out = run(rg, 'REMOVEGLOW', 'SKIP'); z = snap(rg); assert 'from 6 icons' in out and '5 skipped' in out and all(z[n] == b2[n] for n in dots)
        assert {n for n in b2 if z[n] != b2[n]} == gone - set(dots); run(rg, 'UNDO'); assert '1 skipped' in run(rg, 'REMOVEGLOW', 'SKIP', 'DRAWERS'); assert snap(rg) == b2
        # the user's own in Plain go first, but not one that is only a dot itself
        pd = os.path.join(tmp, 'pd'); put(pd, 'Plain/def_tool.info', icon(3, 25, 17, second=True, glow=4)); put(pd, 'Plain/def_disk.info', dot(1, 4)); put(pd, 'Plain/def_project.info', b'rubbish')
        run(rg, 'REMOVEGLOW', env={'ICONSWAPGLOW_DEFAULTS': pd}); z = snap(rg); sz = lambda n: struct.unpack('>HH', parse(z[n])[1]['size'][:4])
        assert sz('K/3.info') == (25, 17) and 2 in parse(z['K/3.info'])[1] and b'FORM' not in z['K/3.info'] and sz('K/1.info') == (44, 26) and sz('K/4.info') == (36, 26); run(rg, 'UNDO')
        # an old icon with the same name first, then the default one, or skipped
        put(olds, '3.info', icon(3, 27, 11))
        run(rg, 'REMOVEGLOW', 'FROM=' + olds); z = snap(rg); assert sz('K/3.info') == (27, 11) and sz('K/4.info') == (36, 26); run(rg, 'UNDO')
        out = run(rg, 'REMOVEGLOW', 'SKIP', 'FROM=' + olds); z = snap(rg); assert '4 skipped' in out and sz('K/3.info') == (27, 11) and z['K/4.info'] == b2['K/4.info']; run(rg, 'UNDO')
        assert snap(rg) == b2; shutil.rmtree(os.path.join(rg, 'K')); os.remove(os.path.join(rg, 'P/IconSwapGlow/Plain/def_tool.info')); b2 = snap(rg)
        put(olds, 'Dot.info', icon(2, 23, 15)); put(olds, 'Full.info', icon(3, 9, 9))
        run(rg, 'REMOVEGLOW', 'DRAWERS', 'FROM=' + olds); z = snap(rg)
        assert {n for n in b2 if z[n] != b2[n]} == {'D/Dot.info'} and parse(z['D/Dot.info'])[1]['size'][:4] == struct.pack('>HH', 23, 15)
        run(rg, 'REMOVEGLOW', 'FROM=' + olds); assert parse(snap(rg)['Full.info'])[1]['size'][:4] == struct.pack('>HH', 30, 20)
        p = os.path.join(rg, 'Full.info'); d = bytearray(open(p, 'rb').read()); d[58:66] = struct.pack('>II', 7, 8); open(p, 'wb').write(d)     # moved since
        run(rg, 'UNDO'); run(rg, 'UNDO'); d = bytearray(big); d[58:66] = struct.pack('>II', 7, 8); assert snap(rg) == {**b2, 'Full.info': bytes(d)}
        # there and back: every icon its own GlowIcon again, and no plain one gets any
        rt = os.path.join(tmp, 'rt'); rp = os.path.join(tmp, 'rp')
        for i, n in enumerate(('Doc', 'A/Doc', 'B/Doc', 'B/C/Doc', 'def_drawer', 'S/def_drawer', 'S/def_harddisk', 'Same', 'A/Same', 'gone', 'P/IconSwapGlow/def_tool')):
            put(rt, n + '.info', icon(2 if 'drawer' in n else 1 if 'disk' in n else 4, 20, 20, glow=30 if 'Same' in n else 20 + i, x=i, tools=[b'N=%d' % i]))
        put(rt, 'C/Same.info', icon(4)); put(rt, 'C/Doc.info', icon(4)); b4 = snap(rt)
        run(rt, 'PUTBACK=' + rp, rc=10); run(rt, 'PUTBACK=' + src, rc=10); run(rt, 'EXPORT=' + rp, env=defs); assert snap(rt) == b4
        for bad in (['LIST'], ['REPLACE'], ['CLEANUP'], ['UNDO'], ['FROM=' + g]): run(rt, 'PUTBACK=' + rp, *bad, rc=10); assert snap(rt) == b4
        run(rt, 'REMOVEGLOW'); assert 'back' in run(rt, 'PUTBACK=' + rp); z = snap(rt)
        assert {n: z[n] for n in b4} == b4, [n for n in b4 if z[n] != b4[n]]
        assert '0 GlowIcons' in run(rt, 'PUTBACK=' + rp); run(rt, 'UNDO'); os.remove(os.path.join(rt, 'gone.info')); run(rt, 'PUTBACK=' + rp); z = snap(rt)
        assert 'gone.info' not in z and all(z[n] == b4[n] for n in b4 if n != 'gone.info')
        # the ordinary way: the same place goes first, the maker's default is the default
        run(rt, 'UNDO'); run(rt, 'FROM=' + rp, 'DOCUMENTS', 'REPLACE'); z = snap(rt); assert all(z[n + '.info'] == b4[n + '.info'] for n in ('Doc', 'A/Doc', 'B/Doc', 'B/C/Doc'))
        put(rt, 'Zz.info', icon(2)); run(rt, 'FROM=' + rp, 'DEFAULTS', 'REPLACE'); assert face(snap(rt)['Zz.info']) == (50, 50)
        # neat rows: nothing overlaps, drawers first, by name, inside the window; only places change
        td = os.path.join(tmp, 'td')
        def win(d, w, sx=0): d = bytearray(d); d[78+4:78+8] = struct.pack('>HH', w, 200); d[78+48:78+56] = struct.pack('>ii', sx, sx); return bytes(d)
        put(td, 'Disk.info', win(icon(1, x=500, y=5), 300)); put(td, 'Zed.info', win(icon(2, 40, 40, glow=1), 222, 33)); put(td, 'Alpha tool.info', icon(3, 60, 20))
        put(td, 'beta.info', icon(4, 16, 50)); put(td, 'Out.info', icon(3, x=300, y=300)); put(td, 'Zed/Out2.info', icon(3, x=301, y=300)); put(td, 'Trash.info', icon(5))
        for i in range(25): put(td, 'Zed/T%02d.info' % i, icon(3, 20 + i * 3 % 40, 20 + i * 7 % 30, glow=1 if i % 2 else None, second=True))
        put(td, 'Zed/Sub.info', icon(2)); put(td, 'Zed/A very long name indeed, longer than the window.info', icon(3)); put(td, 'NoIcon/a.info', icon(3)); put(td, 'NoIcon/b.info', icon(3))
        put(td, 'png.info', b'\x89PNG' + bytes(200)); put(td, 'Argb.info', argb); put(td, '.backdrop', b':Out\n:zed/Out2\n'); b3 = snap(td)
        for bad in (['LIST'], ['REPLACE'], ['REMOVEGLOW'], ['DRAWERS'], ['UNDO'], ['FROM=' + g]): run(td, 'CLEANUP', *bad, rc=10); assert snap(td) == b3
        run(td, 'CLEANUP'); z = snap(td)
        assert z['Out.info'] == b3['Out.info'] and z['Zed/Out2.info'] == b3['Zed/Out2.info'] and z['png.info'] == b3['png.info'] and z['Disk.info'][58:66] == b3['Disk.info'][58:66]
        pos = lambda n: struct.unpack('>ii', z[n][58:66]); assert z['Zed.info'][78+48:78+56] == bytes(8)
        for n in b3:
            if n.endswith('.info') and n != 'png.info':
                m = lambda d: d[:58] + d[66:78] + (d[78:78+48] + d[78+56:] if L(d, 66) else d[78:]); assert m(z[n]) == m(b3[n]), n
        for top, wide in (('', 300 - 22), ('Zed/', 222 - 22), ('NoIcon/', 400)):
            r = []
            for n in z:
                if not n.startswith(top) or '/' in n[len(top):] or not n.endswith('.info') or n in ('Disk.info', 'Out.info', 'Zed/Out2.info', 'png.info'): continue
                d = z[n]; f = d.find(b'FACE'); w, h = (d[f+8] + 1, d[f+9] + 1) if f > 0 else (W(d, 12), W(d, 14)); x, y = pos(n)
                lw = 8 * (len(n) - len(top) - 5); mid = x + w // 2; l = min(x, mid - lw // 2); r.append((l, y, max(x + w, l + lw), y + h + 12, n, d[48]))
                assert l >= 0 and y >= 0 and (r[-1][2] <= wide or 'very long' in n), (r[-1], wide)
            assert len(r) > 1 and all(p[2] <= q[0] or q[2] <= p[0] or p[3] <= q[1] or q[3] <= p[1] for p in r for q in r if p is not q), top
            o = [q[4] for q in sorted(r, key=lambda q: (q[3], q[0]))]; assert o == sorted(o, key=lambda n: (z[n][48] != 2, n.lower())), o
        assert pos('NoIcon/a.info')[1] == pos('NoIcon/b.info')[1]
        assert '0 icons moved' in run(td, 'CLEANUP') and snap(td) == z                 # already neat: no undo file either
        gl2 = icon(3, 60, 20, glow=9); d = z['Alpha tool.info']; put(td, 'Alpha tool.info', gl2[:58] + d[58:66] + gl2[66:])      # another picture since: undo only moves
        run(td, 'UNDO'); d = b3['Alpha tool.info']; assert snap(td) == {**b3, 'Alpha tool.info': gl2[:58] + d[58:66] + gl2[66:]}
        # an undo file larger than the 16 MB a file may have in memory; an icon too large to undo is not touched
        hu = os.path.join(tmp, 'huge'); pad = lambda n: icon(3, 20, 20, glow=2) + bytes(n)
        for i in range(40): put(hu, '%d.info' % i, pad(500000))
        put(hu, 'Big.info', pad(600000)); b2 = snap(hu); assert 'from 40 icons' in run(hu, 'REMOVEGLOW')
        assert os.path.getsize(os.path.join(hu, 'IconSwapGlow.undo1')) > 16 << 20 and snap(hu)['Big.info'] == b2['Big.info']
        run(hu, 'UNDO'); assert snap(hu) == b2
        # moved on Workbench since: undo gives the picture back, not the old place
        p = os.path.join(fix, 'Tools.info'); d = bytearray(a['Tools.info']); d[58:66] = struct.pack('>II', 77, 88)
        open(p, 'wb').write(d); run(fix, 'UNDO')
        d = open(p, 'rb').read(); assert d == icon(2, x=77, y=88), 'moved icon'
        open(p, 'wb').write(b['Tools.info']); assert snap(fix) == b
        # a write that fails half way: the old icon must be back
        run(fix, 'FROM=' + g, 'REPLACE', env={'ICONSWAPGLOW_WRITE_FAIL': 'Tools.info'}, rc=10)
        assert snap(fix)['Tools.info'] == b['Tools.info'], 'half written icon'
        run(fix, 'UNDO'); assert snap(fix) == b
        # an undo file that was cut off
        run(fix, 'FROM=' + g, 'REPLACE'); u = os.path.join(fix, 'IconSwapGlow.undo1'); ud = open(u, 'rb').read()
        first = snap(fix); open(u, 'wb').write(ud[:-3]); run(fix, 'UNDO')
        left = [n for n in b if snap(fix)[n] != b[n]]; assert len(left) == 1, left
        for n in b: open(os.path.join(fix, n), 'wb').write(b[n])
        run(fix, 'UNDO', rc=5); run('/nonexistent', 'FROM=' + g, rc=10); run(fix, 'FROM=' + fix + '/bad', rc=10)
    finally: shutil.rmtree(tmp)

newicons()
synthetic()
if len(sys.argv) > 2: real(sys.argv[1], sys.argv[2:])
print('coretest: all OK')
