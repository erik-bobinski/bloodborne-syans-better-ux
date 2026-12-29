"""Runs the compiled edit_movie on real menu movies. test_movies.py BBPORT_FOLDER GAME_FOLDER"""
import random, struct, sys, time
from pathlib import Path
port, game = map(Path, sys.argv[1:3]); sys.argv = ['build.py', str(port), 'unused']
sys.path.insert(0, str(Path(__file__).resolve().parent)); import build; from build import swf
from unicorn import Uc, UC_ARCH_X86, UC_MODE_64, UcError, UC_PROT_ALL, UC_PROT_READ
from unicorn.x86_const import *
text, sym = build.link(build.MENU_CODE, 'game.ld', 'menus.c', 'movies.c', 'stubs.s')
PAGE, EXTRA = 4096, 1024
def edit(movie, on=build.MENUS):   # with these features switched on. Guard pages: the file ends at one, the output buffer too, so any access outside faults
    u = Uc(UC_ARCH_X86, UC_MODE_64); u.mem_map(0x2007000, 0x5000, UC_PROT_ALL); u.mem_write(build.MENU_CODE[0], text)
    for f in on: u.mem_write(build.MENU_CODE[0] + 4 * f, build.SWITCHED_ON)
    u.mem_map(0x7000000, 0x10000)
    n = len(movie); room = -(-n // PAGE) * PAGE or PAGE; src = 0x10000000 + room - n; u.mem_map(0x10000000, room); u.mem_write(src, movie); u.mem_protect(0x10000000, room, UC_PROT_READ)
    m = n + EXTRA; room = -(-m // PAGE) * PAGE; dst = 0x20000000 + room - m; u.mem_map(0x20000000, room)
    u.mem_write(0x700f000, struct.pack('<Q', 0x2007010)); u.reg_write(UC_X86_REG_RSP, 0x700f000)
    for r, v in ((UC_X86_REG_RDI, dst), (UC_X86_REG_RSI, src), (UC_X86_REG_RDX, n)): u.reg_write(r, v)
    u.emu_start(sym['edit_movie'], 0x2007010); size = u.reg_read(UC_X86_REG_RAX); return bytes(u.mem_read(dst, size))
def tags_ok(d, a, b):
    end = a
    for c, h, body, n in swf.tags(d, a, b):
        assert h == end and body + n <= b; end = body + n
        if c == 39: tags_ok(d, body + 4, body + n)
    assert end == b
def shape(d):   # what a movie holds, for comparing before and after
    _, sp, _ = swf.definitions(d); return {k: swf.placements(d, *v) for k, v in sp.items()}
menu = game / 'dvdroot_ps4/menu'; files = {str(p.relative_to(menu)): p for p in menu.rglob('*.gfx')}
files.update({f'mod {p.parent.parent.name} fe.gfx': p for p in port.glob('mods/*/menu/fe.gfx')})   # HUD mods installed there
cases = {k: p.read_bytes() for k, p in files.items()}
for w in (2580, 3840): cases[f'ultrawide {w} fe.gfx'] = swf.layout(cases['fe.gfx'], w, (w - 1920) / 2); cases[f'ultrawide {w} itemlist'] = swf.layout(cases['itemlist_weapon.gfx'], w) or cases['itemlist_weapon.gfx']
changed = []
for name, d in cases.items():
    out = edit(d)
    if out == d: continue
    changed.append(name); assert struct.unpack_from('<I', out, 4)[0] == len(out); s = swf.stage_start(out); tags_ok(out, s, len(out)); a, b = shape(d), shape(out)
    if 'fe.gfx' in name:
        hud = swf.placements(d, swf.stage_start(d), len(d))['PlayerHUD']; assert b[hud] == {**a[hud], 'NextItem': 60001} and 'ItemIcon' in b[60001]; b.pop(60001); b[hud].pop('NextItem')
    if name == 'inventory.gfx':                              # one more tab, one more picture; every old frame as it was
        row = swf.placements(d, swf.stage_start(d), len(d))['ItemCategory']; cell = a[row]['Item_0_8']; assert b[row] == {**a[row], 'Item_0_9': cell}; b[row].pop('Item_0_9')
        def frames(m):
            f = [[]]
            for c, _, body, n in swf.tags(m, *swf.definitions(m)[1][cell]):
                if c == 1: f.append([])
                elif c: f[-1].append(m[body:body + n])
            return f[:-1]
        was, now = frames(d), frames(out); assert len(was) == 60 and now[:60] == was and len(now) == 61 and len(now[60]) == 1 and struct.unpack_from('<H', now[60][0], 3)[0] == build.SUITCASE
        start = swf.definitions(out)[1][cell][0]; assert struct.unpack_from('<H', out, start - 2)[0] == 61
        shape_tag = next(out[body:body + n] for c, _, body, n in swf.tags(out, s, len(out)) if c == 2 and struct.unpack_from('<H', out, body)[0] == build.SUITCASE)
        texture = next(struct.unpack_from('<H', d, body)[0] for c, _, body, n in swf.tags(d, swf.stage_start(d), len(d)) if c == 1009 and b'\x11MENU_Common_00100' in d[body:body + n]); assert struct.unpack_from('<H', shape_tag, 11)[0] == texture
    assert a == b and edit(out) == out, name                 # nothing else changed; a second pass finds nothing to do
want = {'inventory.gfx'} | {f'itemlist_{k}.gfx' for k in ('normalitem', 'weapon', 'protector', 'gem')} | {k for k in cases if k == 'fe.gfx' or k.startswith(('ultrawide', 'mod '))}
assert set(changed) == want, set(changed) ^ want
print(len(cases), 'movies;', 'changed:', sorted(changed))
whole = {k: edit(cases[k]) for k in want}                    # a feature alone changes its own movies, as with all of them on
owner = lambda k: build.RECENT if k == 'inventory.gfx' else build.DISCARD if 'itemlist' in k else build.PREVIEW
for f in build.MENUS:
    for k in want: assert edit(cases[k], [f]) == (whole[k] if owner(k) == f else cases[k]), (build.PATCHES[f][0], k)
print('each feature alone changes only its own')
r = random.Random(1); t0 = time.time(); n = 0
small = cases['itemlist_gem.gfx']; big = cases['fe.gfx']; tabs = cases['inventory.gfx']
while time.time() - t0 < 12:                                 # damaged files: never outside the buffers, never endless
    d = bytearray(big if n % 4 == 0 else tabs if n % 4 == 1 else small)
    if n % 2: d = d[:r.randrange(1, len(d))]
    for _ in range(r.randrange(1, 30)): d[r.randrange(len(d))] = r.randrange(256)
    try: edit(bytes(d))
    except UcError as e: (Path(sys.argv[2] + '.bad')).write_bytes(bytes(d)); raise SystemExit(f'damaged file {n}: {e}')
    n += 1
print(n, 'damaged files handled')
