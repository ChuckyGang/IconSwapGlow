#!/usr/bin/env python3
"""The window (host/iconswapglow-gui) driven by a script, without a display."""
import os, shutil, subprocess, sys, tempfile
sys.argv = sys.argv[:1]
import coretest as c                                    # runs the core test first
GUI = os.path.join(c.HERE, '..', 'host', 'iconswapglow-gui')
def gui(tmp, size, lines, rc=0):
    s = os.path.join(tmp, 'script'); open(s, 'w').write('\n'.join(lines) + '\n')
    r = subprocess.run([GUI], capture_output=True, timeout=60, env=dict(os.environ, ICONSWAPGLOW_GUI_HEADLESS='1',
                       ICONSWAPGLOW_GUI_SIZE=size, ICONSWAPGLOW_GUI_SCRIPT=s))
    out = r.stdout.decode('latin-1')
    assert r.returncode == rc, (r.returncode, out[-1500:], r.stderr.decode()[-2500:])
    return out
FIXCH, ICONCH, PROGRAMS, PICK, GENERIC, TICKALL, REPLACE, UNDO = 3, 5, 8, 12, 13, 14, 16, 17
for size in ('800x600', '640x256'):
    tmp = tempfile.mkdtemp()
    fix, g = os.path.join(tmp, 'fix'), os.path.join(tmp, 'glow')
    def put(root, name, data):
        p = os.path.join(root, name); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(data)
    for n, d in (('A.info', c.icon(2, 40, 40, glow=1)), ('def_drawer.info', c.icon(2, 41, 41, glow=2)),
                 ('Ed.info', c.icon(3, 30, 30, glow=3)), ('def_tool.info', c.icon(3, 31, 31, glow=4))): put(g, n, d)
    for n in 'ABC': put(fix, n + '.info', c.icon(2))
    put(fix, 'A/Ed.info', c.icon(3)); put(fix, 'A/Other.info', c.icon(3, tools=[b'X=1']))
    before = c.snap(fix)
    start = ['gadid %d' % FIXCH, 'set 2 ' + fix, 'gadid %d' % ICONCH, 'set 2 ' + g]
    size_of = lambda n: c.face(c.snap(fix)[n])
    wh = lambda a: (a, a)
    # as suggested: A by name, B and C the default drawer, programs untouched
    gui(tmp, size, start + ['gadid %d' % REPLACE])
    assert [size_of(n + '.info') for n in 'ABC'] == [wh(40), wh(41), wh(41)], size
    assert c.snap(fix)['A/Ed.info'] == before['A/Ed.info']
    o = gui(tmp, size, start + ['gadid %d' % UNDO, 'dump'])
    assert c.snap(fix) == before and '"Undo"' in o and 'DISABLED' in o.split('"Undo"')[1].split('\n')[0]
    # a picked picture for every selected line: down, shift is not scriptable, Ctrl-A is
    key = ['key 1']
    gui(tmp, size, start + ['gadid %d' % PROGRAMS] + key + ['gadid %d' % PICK, 'wclick 40 85', 'enter', 'gadid %d' % REPLACE])
    s = {size_of(n) for n in before}
    assert len(s) == 1 and s != {None}, (size, s)
    c.undo(fix, before)
    # "Make default": writes the file (makes the drawer), and the main window uses it at once
    os.environ['ICONSWAPGLOW_DEFAULTS'] = os.path.join(tmp, 'defs')
    gui(tmp, size, start + key + ['gadid %d' % PICK, 'wclick 40 85', 'gadid 6', 'esc', 'gadid %d' % REPLACE])
    d = open(os.path.join(tmp, 'defs', 'def_drawer.info'), 'rb').read()
    assert d == open(os.path.join(g, 'A.info'), 'rb').read() and {size_of(n + '.info') for n in 'ABC'} == {wh(40)}
    c.undo(fix, before)
    os.environ['ICONSWAPGLOW_DEFAULTS'] = '/nonexistent/x'
    gui(tmp, size, start + key + ['gadid %d' % PICK, 'wclick 40 85', 'gadid 6', 'esc'])
    assert not os.path.exists('/nonexistent')
    # the window with the default icons: fill, choose for a program, clear; a cleared default is gone from the list
    defs = os.environ['ICONSWAPGLOW_DEFAULTS'] = os.path.join(tmp, 'defs2'); rd = lambda *p: open(os.path.join(*p), 'rb').read()
    gui(tmp, size, ['gadid 19', 'expect Default icons', 'gadid 20', 'set 2 ' + g, 'expect Default icons', 'esc'])
    assert sorted(os.listdir(defs)) == ['def_drawer.info', 'def_tool.info'] and rd(defs, 'def_drawer.info') == rd(g, 'def_drawer.info')
    # some are set already: asks. Cancel, only the empty ones, replace; the same pictures again: nothing to ask
    g2 = os.path.join(tmp, 'glow2'); put(g2, 'def_drawer.info', c.icon(2, 42, 42, glow=5)); put(g2, 'def_project.info', c.icon(4, 43, 43, glow=6))
    old = rd(defs, 'def_drawer.info'); fill = lambda *a: gui(tmp, size, ['gadid 19', 'gadid 20', 'set 2 ' + g2] + list(a))
    fill('expect already: 1', 'esc', 'expect Default icons', 'esc'); assert sorted(os.listdir(defs)) == ['def_drawer.info', 'def_tool.info'] and rd(defs, 'def_drawer.info') == old
    fill('expect already: 1', 'gadid 2', 'expect Default icons', 'esc'); assert rd(defs, 'def_drawer.info') == old and rd(defs, 'def_project.info') == rd(g2, 'def_project.info')
    fill('expect already: 1', 'gadid 1', 'expect Default icons', 'esc'); assert rd(defs, 'def_drawer.info') == rd(g2, 'def_drawer.info')
    fill('expect Default icons', 'esc'); os.remove(os.path.join(defs, 'def_project.info'))
    gui(tmp, size, ['gadid 19', 'gadid 13', 'gadid 3', 'expect Pick an icon', 'set 8 ' + g, 'set 3 ed', 'wclick 40 85', 'enter', 'gadid 21'])
    assert rd(defs, 'def_tool.info') == rd(g, 'Ed.info')
    gui(tmp, size, start[:2] + key + ['gadid 13', 'gadid 19', 'gadid 12', 'esc', 'wclick 60 100', 'gadid %d' % REPLACE])
    assert os.listdir(defs) == ['def_tool.info'] and c.snap(fix) == before
    # export: from, to; the new drawer IconPack in a drawer that is not empty
    gui(tmp, size, start[:2] + ['gadid 20', 'gadid 1', 'set 2 ' + g, 'set 2 ' + tmp])
    assert sorted(c.snap(os.path.join(tmp, 'IconPack'))) == ['A.info', 'Ed.info', 'IconSwapGlow.list', 'Original/def_tool.info', 'def_drawer.info', 'def_tool.info']
    # remove glow: Cancel changes nothing, "Remove" does it, and the icons are in the list then
    ga = c.snap(g); fixg = ['gadid %d' % FIXCH, 'set 2 ' + g]
    gui(tmp, size, fixg + ['gadid 22', 'expect ALL icons', 'esc']); assert c.snap(g) == ga
    o = gui(tmp, size, fixg + ['gadid 22', 'expect inside them', 'gadid 1', 'dump']); z = c.snap(g)
    assert all(b'FORM' not in z[n] for n in ga) and 'total=2' in o             # the two drawers
    gui(tmp, size, fixg + ['gadid %d' % UNDO]); assert c.snap(g) == ga
    # there and back with that pack
    gui(tmp, size, fixg + ['gadid 22', 'gadid 1']); assert c.snap(g) != ga
    gui(tmp, size, fixg + ['gadid 20', 'expect Put back', 'gadid 2', 'set 2 ' + os.path.join(tmp, 'IconPack')]); z = c.snap(g)
    assert all(z[n] == ga[n] for n in ga); gui(tmp, size, fixg + ['gadid %d' % UNDO]); gui(tmp, size, fixg + ['gadid %d' % UNDO]); assert c.snap(g) == ga
    # a click on "Now" shows the old-style picture, and again the GlowIcon; nothing changes
    nowc = 'wclick %d 110' % (550 if size[0] == '8' else 470); sh = [os.path.join(tmp, 's%d' % i) for i in range(3)]
    gui(tmp, size, fixg + ['shot ' + sh[0], nowc, 'shot ' + sh[1], nowc, 'shot ' + sh[2]]); sh = [open(x, 'rb').read() for x in sh]
    assert sh[0] == sh[2] != sh[1] and c.snap(g) == ga
    # some with only a dot: asks what those get. Skip selects them, in the kinds they are of
    dl = os.path.join(tmp, 'dl'); big = c.icon(3, 40, 40, glow=7); put(dl, 'Dot.info', c.icon(3, 4, 4, fill=0) + big[big.index(b'FORM'):]); put(dl, 'Full.info', c.icon(2, 20, 20, glow=9))
    db = c.snap(dl); fixd = ['gadid %d' % FIXCH, 'set 2 ' + dl]; w = lambda: c.W(c.snap(dl)['Dot.info'], 12); rm = fixd + ['gadid 22', 'expect 1 of the 2']
    gui(tmp, size, rm + ['esc']); assert c.snap(dl) == db
    gui(tmp, size, rm + ['gadid 1']); assert w() == 48 and b'FORM' not in b''.join(c.snap(dl)[n] for n in db); c.undo(dl, db)
    gui(tmp, size, rm + ['gadid 2', 'set 2 ' + fix]); assert w() == 48; c.undo(dl, db)
    gui(tmp, size, rm + ['gadid 3']); assert w() == 40; c.undo(dl, db)
    o = gui(tmp, size, rm + ['gadid 4', 'dump']); z = c.snap(dl); assert z['Dot.info'] == db['Dot.info'] and b'FORM' not in z['Full.info'] and 'total=1' in o
    gui(tmp, size, fixd + ['gadid 22', 'expect 1 of the 1', 'esc']); c.undo(dl, db)
    # "Find empty": only the one with a dot, of a kind that was not chosen; again: all. For 3.1 fills it, then there are none
    tot = lambda *a: [int(x.split('total=')[1].split()[0]) for x in gui(tmp, size, list(a)).split('\n') if 'total=' in x]
    assert tot(*fixd, 'dump', 'gadid 26', 'dump', 'gadid 26', 'dump') == [1, 1, 2] and tot(*fixd, 'gadid 26', 'gadid 21', 'gadid 2', 'dump', 'gadid 26', 'dump') == [2, 2]
    assert tot(*fixg, 'dump', 'gadid 26', 'dump') == [2, 2]; c.undo(dl, db)
    # after "For 3.1..." there are no dots any more; and nothing to remove when there are no GlowIcons
    gui(tmp, size, fixd + ['gadid 21', 'gadid 2', 'gadid 22', 'expect inside them', 'gadid 1', 'gadid 22', 'wclick 9 5']); assert w() == 40
    c.run(dl, 'UNDO'); c.undo(dl, db)
    # GlowIcons are in the list, but only change when asked: Tick all leaves them, the box and a click on "New" do not
    gl = os.path.join(tmp, 'gl'); put(gl, 'One.info', c.icon(2, 20, 20, glow=9)); put(gl, 'Two.info', c.icon(2)); gb = c.snap(gl)
    base = ['gadid %d' % FIXCH, 'set 2 ' + gl, 'gadid %d' % ICONCH, 'set 2 ' + g]; new = 'wclick %d 110' % (int(size[:3]) and (700 if size[0] == '8' else 580))
    o = gui(tmp, size, base + ['dump', 'gadid %d' % TICKALL, 'gadid %d' % REPLACE]); z = c.snap(gl)
    assert 'total=2' in o and z['One.info'] == gb['One.info'] and z['Two.info'] != gb['Two.info']; c.undo(gl, gb)
    gui(tmp, size, base + ['gadid 15', 'key 1', 'wclick 60 100', new, 'expect Pick an icon', 'wclick 40 85', 'enter', 'gadid %d' % REPLACE]); z = c.snap(gl)
    ch = [n for n in gb if z[n] != gb[n]]; assert len(ch) == 1 and c.parse(z[ch[0]])[1]['form'], ch
    gui(tmp, size, base[2:] + [new]); c.undo(gl, gb)
    gui(tmp, size, base + ['gadid 15', 'wclick 60 100', new, 'wclick 40 85', 'enter', 'gadid %d' % REPLACE, new, 'expect Pick an icon', 'wclick 130 85', 'enter', 'gadid %d' % REPLACE])   # twice
    assert c.snap(gl).keys() >= {'IconSwapGlow.undo1', 'IconSwapGlow.undo2'}; c.run(gl, 'UNDO'); c.undo(gl, gb)
    # nothing chosen under Icons: pictures from anywhere.  A plain one cannot be used, a drawer opens, a NewIcon becomes a GlowIcon
    br = os.path.join(tmp, 'br'); pix = [i % 3 for i in range(30 * 20)]; pal = [1, 2, 3, 40, 50, 60, 7, 8, 9]
    put(br, 'Deep/New.info', c.icon(3, tools=[b' ', b'S=1'] + c.newicon(30, 20, pal, pix))); put(br, 'Deep.info', c.icon(2, 33, 33, glow=6)); put(br, 'Plain.info', c.icon(3))
    one = base[:2] + ['wclick 60 100', new, 'expect Pick an icon', 'set 8 ' + br]; do = ['gadid %d' % REPLACE]
    changed = lambda: [z[n] for n in gb if z[n] != gb[n]]
    gui(tmp, size, one + ['wclick 130 85', 'gadid 5', 'expect Pick an icon', 'gadid 6', 'expect Pick an icon', 'enter', 'expect Pick an icon', 'esc'] + do); assert c.snap(gl) == gb
    gui(tmp, size, one + ['wclick 40 85', 'gadid 5'] + do); z = c.snap(gl); assert [c.face(d) for d in changed()] == [(33, 33)]; c.undo(gl, gb)       # the drawer's own icon
    for go in (['gadid 9'], ['enter'], ['gadid 9', 'gadid 10', 'enter']):                 # Open, Return, and there again after Parent
        gui(tmp, size, one + ['wclick 40 85'] + go + ['wclick 40 85', 'enter'] + do); z = c.snap(gl); d, = changed(); assert c.unglow(d) == ((30, 20), [(pix, pal, 0)])
        assert b'IM1=' not in d and b'S=1' not in d; c.undo(gl, gb)
    gui(tmp, size, one + ['set 8 /nonexistent', 'expect Pick an icon', 'gadid 5', 'gadid 11', 'gadid 10', 'esc'] + do); assert c.snap(gl) == gb
    # a picture picked by browsing survives another collection; "Name has" works there too
    gui(tmp, size, one + ['set 3 plai', 'wclick 130 85', 'gadid 5', 'expect Pick an icon', 'set 3 ', 'wclick 40 85', 'gadid 5'] + base[2:] + do); z = c.snap(gl)
    assert (33, 33) in [c.face(d) for d in changed()]; c.undo(gl, gb)
    # a NewIcon in the list: its own picture, when ticked
    nl = os.path.join(tmp, 'nl'); put(nl, 'N.info', open(os.path.join(br, 'Deep/New.info'), 'rb').read()); nb = c.snap(nl); ns = ['gadid %d' % FIXCH, 'set 2 ' + nl, 'gadid %d' % PROGRAMS]
    gui(tmp, size, ns + do); assert c.snap(nl) == nb
    put(nl, 'O.info', c.icon(3)); nb = c.snap(nl); tn = ['gadid 24']           # "Tick NewIcons": those and no others
    gui(tmp, size, base[:2] + tn + do); assert c.snap(gl) == gb
    gui(tmp, size, ns + base[2:] + ['gadid 11', 'gadid 15'] + tn + do); z = c.snap(nl); assert z['O.info'] == nb['O.info'] and c.unglow(z['N.info']) == ((30, 20), [(pix, pal, 0)]); c.undo(nl, nb)
    gui(tmp, size, ns + ['gadid 11', 'gadid %d' % TICKALL] + do); z = c.snap(nl); assert z['N.info'].startswith(nb['N.info']) and c.unglow(z['N.info']) == ((30, 20), [(pix, pal, 0)]); c.undo(nl, nb)
    # the default goes before its own picture; all NewIcons are selected then, so one pick is for all
    put(nl, 'N2.info', nb['N.info']); nb = c.snap(nl); gui(tmp, size, ns + base[2:] + ['gadid 15'] + tn + do); z = c.snap(nl)
    assert [c.face(z[k]) for k in ('N.info', 'N2.info', 'O.info')] == [(30, 30), (30, 30), None]; c.undo(nl, nb)
    for how in (new, 'gadid %d' % PICK):
        gui(tmp, size, ns + ['gadid 25'] + tn + [how, 'expect Pick an icon', 'set 8 ' + br, 'wclick 40 85', 'gadid 5'] + do); z = c.snap(nl)
        assert [c.face(z[k]) for k in ('N.info', 'N2.info', 'O.info')] == [(33, 33), (33, 33), (30, 30)]; c.undo(nl, nb)
    os.remove(os.path.join(nl, 'N2.info')); nb = c.snap(nl)
    gui(tmp, size, ns + [new, 'expect Pick an icon', 'esc'])                     # a line is always selected
    # "Hide unticked": only the ticked lines, "Tick NewIcons" brings hidden ones back, Replace does just those
    n = lambda *a: [int(x.split('total=')[1].split()[0]) for x in gui(tmp, size, list(a)).split('\n') if 'total=' in x][0]; hs = ns + base[2:]
    assert n(*hs, 'dump') == 2 and n(*hs, 'gadid 25', 'dump') == 1 and n(*hs, 'gadid 25', 'gadid 15', 'dump') <= 1 and n(*hs, 'gadid 25', 'gadid 25', 'dump') == 2
    assert n(*hs, 'gadid 25', 'gadid 24', 'dump') == 2 and n(*hs, 'gadid 25', 'gadid 15', 'gadid %d' % TICKALL, 'dump') == 2
    gui(tmp, size, hs + ['gadid 25', 'gadid 15', 'gadid 24', 'key 1', 'wclick 60 100'] + do); assert c.snap(nl)['O.info'] == nb['O.info']
    gui(tmp, size, hs + ['gadid 25', 'gadid 15', 'gadid 24'] + do); z = c.snap(nl); assert z['O.info'] == nb['O.info'] and z['N.info'] != nb['N.info']; c.run(nl, 'UNDO')
    # clean up: Cancel, then for real
    gui(tmp, size, fixg + ['gadid 23', 'expect neat rows', 'esc']); assert c.snap(g) == ga
    o = gui(tmp, size, fixg + ['gadid 23', 'gadid 1', 'dump']); assert c.snap(g) != ga and 'DISABLED' not in o.split('"Undo"')[1].split('\n')[0]
    gui(tmp, size, fixg + ['gadid %d' % UNDO]); assert c.snap(g) == ga
    # cancel, about, empty choices, quit
    gui(tmp, size, start + ['gadid %d' % PICK, 'expect Now', ] if 0 else start + key + ['gadid %d' % PICK, 'expect Pick an icon', 'esc',
        'gadid %d' % GENERIC, 'gadid %d' % TICKALL, 'gadid 18', 'expect github.com/ChuckyGang/IconSwapGlow', 'esc', 'wclick 9 5'])
    assert c.snap(fix) == before
    shutil.rmtree(tmp)
print('guitest: all OK')
