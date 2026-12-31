#!/usr/bin/env python3
"""Builds "syan's Better UX.xml": one patch file with a patch for each feature, all of them switched on and off separately.
build.py BBPORT_FOLDER OUT_FOLDER   (needs clang and ld.lld; paths below)"""
import struct, subprocess, sys, tempfile
from pathlib import Path
from xml.sax.saxutils import quoteattr
HERE = Path(__file__).resolve().parent
LLVM = Path('C:/msys64/clang64/bin')
port, out = map(Path, sys.argv[1:3])
sys.path.insert(0, str(port / 'scripts'))
import hud_layout as swf, patches  # noqa: E402  (bbport's own GFX and eboot readers)

# ---- code ----
NAME, VERSION = "syan's Better UX", '1.3.1'
CALL, JUMP = b'\xe8', b'\xe9'
PREVIEW, FIRST, DISCARD, RECENT = MENUS = range(4)        # as in switches.h
SPRINT = 4
PATCHES = [  # in the order of the numbers above: name, note
    ('Next Item Preview', 'A small box beside the current quick item shows what D-pad down switches to.'),
    ('Hold for First Item', 'Holding D-pad down goes back to the first quick item.'),
    ('Discard Selected', 'Mark several items in the inventory and discard them together.'),
    ('Recent Items', 'A first inventory tab with the last 100 items you got, newest on top.'),
    ('Free Lock-On Sprint', 'Sprint in any direction while locked on, not only towards the target.'),
]
HOOKS = [  # offset, original bytes, kind, our function, the features that need it
    (0xda93, 'e8282e0000', CALL, 'read_header', {PREVIEW, DISCARD, RECENT}),    # Scaleform: a movie file was opened
    (0x11dc2, 'e8f9eaffff', CALL, 'read_header', {PREVIEW, DISCARD, RECENT}),   # ... to look at its header only
    (0x1bf7cf1, 'e85aaaffff', CALL, 's_active', {PREVIEW}),          # HUD update: the active item's widget
    (0x1bf50f8, 'e8e3e3ffff', CALL, 'hud_built', {PREVIEW}),         # HUD movie: PlayerHUD is made
    (0x1bf9f4e, 'e80d7d39ff', CALL, 's_next', {FIRST, DISCARD}),     # play: is "next item" pressed (ends the marking too)
    (0x1ba14cc, '488dbdb0e5ffff', JUMP, 's_line', {DISCARD}),        # inventory popup: after its Discard line
    (0x1ba2d76, '418bbf68200000', CALL, 's_decide', {DISCARD}),      # ... may the chosen line run (not at 0x1ba2d81: BBSC's trading hooks that)
    (0x1ba0e70, '554889e54157', JUMP, 'item_popup', {DISCARD}),      # inventory: an item was chosen
    (0x1b9a660, 'e8cbb0f3ff', CALL, 'page_button', {DISCARD, RECENT}), # inventory page: its Display button is added
    (0x1ba6400, '554889e54157', JUMP, 'display_enabled', {DISCARD}), # ... is that button shown
    (0x1ba9b00, '554889e5488b7f08', JUMP, 'return_action', {DISCARD}), # ... Return was pressed
    (0x1b12608, 'e823c61400', CALL, 'row_draw', {DISCARD, RECENT}),  # item list: a row is drawn
    (0x17d9204, '83f8ff750a', CALL, 's_picked', {RECENT}),           # an item was given to the player: after it is in the inventory
    (0x1310624, '83f8ff7528', CALL, 's_given', {RECENT}),            # ... by an event script
    (0x1b5c959, '83f8ff0f8489000000', CALL, 's_bought', {RECENT}),   # ... or bought in a shop
    (0x1c81450, '554889e54157', JUMP, 's_tabs', {RECENT}),           # inventory: its tabs are listed
    (0x1b9b96d, 'e88edd0c00', CALL, 'tab_title', {RECENT}),          # ... the name of the tab shown
    (0x1c70490, 'e89b00ffff', CALL, 's_sort', {RECENT}),             # ... its items are sorted
    (0x1c607a4, 'e877d9ffff', CALL, 'sort_value', {RECENT}),         # ... by this value of each
    (0x1b9d57b, 'e89064f7ff', CALL, 's_panel', {RECENT}),            # ... the details of the item under the cursor
    (0x1b9adab, 'e8c0ef0c00', CALL, 's_second', {RECENT}),           # ... and whether they have a second page
    (0x156d662, 'e8e9d3ffff', CALL, 'save_slot', {RECENT}),          # a character is written for the save file
    (0x156b970, '554889e54157', JUMP, 'load_slot', {RECENT}),        # ... and read
    (0x1890b27, '80bb4502000000', CALL, 's_facing', {SPRINT}),       # lock-on: the player is to face the target
    (0x1890c95, '80bb4502000000', CALL, 's_facing', {SPRINT}),       # ... while the target is looked for again
    (0x150e85e, 'c5fa5905e6794103', CALL, 's_speed', {SPRINT}),      # a character turns: how fast
    (0x1a19116, 'c5fa1185d0feffff', CALL, 's_turn', {SPRINT}),       # the player's script: TurnAngle
    (0x1a142f1, '488b8bc8010000', CALL, 's_effect', {SPRINT}),       # ... has the player a special effect
]
PAD = {5: b'', 7: b'\x66\x90', 8: b'\x0f\x1f\x00', 9: b'\x0f\x1f\x40\0'}
MENU_CODE, SPRINT_CODE = (0x20079a0, 0x200b020), (0x200b0e0, 0x200c5c0)
SWITCHED_ON = bytes.fromhex('2b4f4e2b')                   # switches.h
OLD_FILE = 'Better Menus.xml'                             # the mod's file up to 1.2

def run(*a): subprocess.run([str(x) for x in a], check=True)

def link(cave, script, *sources):
    """Compiles the sources to one block of code at `cave`; its bytes and the addresses of its functions."""
    with tempfile.TemporaryDirectory() as t:
        t = Path(t); objects = []
        (t / 'movie_data.h').write_text(movie_data())
        cc = [LLVM / 'clang.exe', '--target=x86_64-unknown-linux-gnu']
        flags = ['-Os', '-Wall', '-Werror', '-ffreestanding', '-fno-builtin', '-mno-red-zone', '-fno-stack-protector',
                 '-fno-asynchronous-unwind-tables', '-fpie', '-fno-jump-tables', '-I', t, '-I', HERE]
        for name in sources:
            objects.append(t / (name + '.o')); run(*cc, *(flags if name.endswith('.c') else []), '-c', HERE / name, '-o', objects[-1])
        kinds = subprocess.run([str(LLVM / 'llvm-objdump.exe'), '-r', *map(str, objects)], capture_output=True, text=True, check=True).stdout
        kinds = {w for l in kinds.splitlines() for w in l.split() if w.startswith('R_X86_64')}
        assert kinds <= {'R_X86_64_PC32', 'R_X86_64_PLT32'}, f'absolute addresses in the code: {kinds}'
        run(LLVM / 'ld.lld.exe', '-m', 'elf_x86_64', '-static', '-e', '0', '-T', HERE / script, '-o', t / 'm.elf', *objects)
        elf = (t / 'm.elf').read_bytes()
    shoff, = struct.unpack_from('<Q', elf, 0x28); num, stri = struct.unpack_from('<HH', elf, 0x3c)
    S = [struct.unpack_from('<IIQQQQIIQQ', elf, shoff + 64 * i) for i in range(num)]
    names = elf[S[stri][4]:S[stri][4] + S[stri][5]]
    name = lambda s: names[s[0]:names.index(b'\0', s[0])].decode()
    sec = {name(s): s for s in S}
    text = elf[sec['.text'][4]:sec['.text'][4] + sec['.text'][5]]
    assert sec['.text'][3] == cave[0] and len(text) <= cave[1] - cave[0] and not {'.data', '.got'} & set(sec)
    st, sy = sec['.strtab'], sec['.symtab']
    strs = elf[st[4]:st[4] + st[5]]; sym = {}
    for i in range(sy[5] // 24):
        n, _, _, _, v, _ = struct.unpack_from('<IBBHQQ', elf, sy[4] + 24 * i)
        sym[strs[n:strs.index(b'\0', n)].decode()] = v
    return text, sym

def lines(at, data): return [(at + i, data[i:i + 256]) for i in range(0, len(data), 256)]

def patch_writes():
    """[writes of each patch]: the block of code it needs, its mark, its hooks."""
    menus, sym = link(MENU_CODE, 'game.ld', 'menus.c', 'movies.c', 'stubs.s')
    sprint, more = link(SPRINT_CODE, 'sprint.ld', 'sprint.c', 'sprint.s')
    assert sym['switches'] == MENU_CODE[0] and menus[:16] == bytes(16)
    shared = lines(MENU_CODE[0] + 16, menus[16:])         # not the marks: another feature's patch may have set them
    writes = [shared + [(MENU_CODE[0] + 4 * f, SWITCHED_ON)] for f in MENUS] + [lines(SPRINT_CODE[0], sprint)]
    for at, old, kind, target, users in HOOKS:
        new = kind + struct.pack('<i', (more if users == {SPRINT} else sym)[target] - (at + 5))
        size = len(bytes.fromhex(old))
        if kind == CALL or size == 7: new += PAD[size]
        for f in users: writes[f].append((at, new))
    print(f'menus: {len(menus)} of {MENU_CODE[1] - MENU_CODE[0]} bytes; sprint: {len(sprint)} of {SPRINT_CODE[1] - SPRINT_CODE[0]}')
    return writes

def check(writes):
    elf = (port / 'out/eboot.elf').read_bytes()
    for at, old, _, t, _ in HOOKS:
        old = bytes.fromhex(old); now = patches.eboot_bytes(elf, at, at + len(old))
        assert now == old, f'{t}: {at:#x} holds {now.hex()}, expected {old.hex()}'
    marks = patches.eboot_bytes(elf, MENU_CODE[0], MENU_CODE[0] + 16)
    assert all(marks[i:i + 4] != SWITCHED_ON for i in range(0, 16, 4)), 'a mark is there without its patch'
    same = {}                                             # any mix of the patches, in any order, gives the same bytes
    for p in writes:
        for o, d in p:
            for i, v in enumerate(d): assert same.setdefault(o + i, v) == v, f'two patches differ at {o + i:#x}'
    blob = (port / 'out/patches.bin').read_bytes(); n, = struct.unpack_from('<Q', blob, 16); p = 24; taken = []
    for _ in range(n):
        o, l = struct.unpack_from('<QQ', blob, p); p += 16 + l; taken.append((o, o + l))
    if any((port / 'patches' / f).is_file() for f in (OLD_FILE, NAME + '.xml')): # this mod, in any version, is in the list of the last start too
        own = [MENU_CODE, SPRINT_CODE] + [(h[0], h[0] + len(bytes.fromhex(h[1]))) for h in HOOKS]
        taken = [(a, b) for a, b in taken if not any(x <= a and b <= y for x, y in own)]
    for m in patches.ET.parse(port / 'patches/Bloodborne.xml').getroot().iter('Metadata'):
        if m.get('AppVer') != '01.09': continue
        for l in m.iter('Line'):
            try: o = int(l.get('Address'), 0) - 0x400000; taken.append((o, o + len(patches.encode(l))))
            except (TypeError, ValueError): pass
    for a, b in taken:
        hit = [o for o in range(a, b) if o in same]
        assert not hit, f'{hit[0]:#x} is in a patch of bbport'
    print(f'checked: {len(HOOKS)} hooks hold the 1.09 bytes, nothing overlaps {len(taken)} bbport writes, the patches agree with each other')

def write_xml(writes, path):
    ids = sorted(patches.BLOODBORNE_IDS)
    x = ['<?xml version="1.0" encoding="utf-8"?>', '<Patch>', '    <TitleID>', *(f'        <ID>{i}</ID>' for i in ids), '    </TitleID>']
    for (name, note), p in zip(PATCHES, writes):          # the launcher shows the author behind the name: the version is seen there
        x += [f'    <Metadata Title="Bloodborne" Name={quoteattr(name)} Note={quoteattr(note)} Author="syan, v{VERSION}" PatchVer="{VERSION}" AppVer="01.09" AppElf="eboot.bin" isEnabled="true">',
              '        <PatchList>', *(f'            <Line Type="bytes" Address="{o + 0x400000:#010x}" Value="{d.hex()}"/>' for o, d in p),
              '        </PatchList>', '    </Metadata>']
    x += ['</Patch>', '']
    path.parent.mkdir(parents=True, exist_ok=True); path.write_text('\n'.join(x), encoding='utf-8', newline='\n')

# ---- ready-made movie tags for movies.c ----
SCALE, LEFT, TOP, DEPTH = 0.5, 105.0, -49.0, 28           # the preview, in PlayerHUD's stage pixels
SLOT = (-59.3, 52.9)                                      # the slot's top left corner in ActiveItem
NEXT_ITEM, MARK, SUITCASE = 60001, 60002, 60003           # character ids no menu movie uses
TAB_FRAME, TAB_X = 61, 905.65                             # the new picture's frame in the tabs; the tenth tab, one step after the ninth
CASE_AT, CASE_TINT = (880, 160), (0.84, 0.955, 0.96)      # the game's own suitcase in MENU_Common_00100, tinted like the other tabs

def polygon_shape(char, polygons, bounds):
    """DefineShape3 of filled polygons: [(fill rgba, line rgba or None, line width, [(x, y)])], in stage pixels."""
    w = swf.Writer()
    def rect(x0, y0, x1, y1):
        v = [round(k * 20) for k in (x0, x1, y0, y1)]; n = swf.signed_bits(*v); w.unsigned(n, 5)
        for k in v: w.unsigned(k & ((1 << n) - 1), n)
    rect(*bounds); head = w.bytes()
    lines = [p for p in polygons if p[1]]
    styles = bytes([len(polygons)]) + b''.join(b'\0' + bytes(p[0]) for p in polygons)
    styles += bytes([len(lines)]) + b''.join(struct.pack('<H', round(p[2] * 20)) + bytes(p[1]) for p in lines)
    w = swf.Writer(); fb = len(polygons).bit_length(); lb = max(1, len(lines).bit_length()); w.unsigned(fb, 4); w.unsigned(lb, 4)
    for i, (_, line, _, pts) in enumerate(polygons, 1):
        pts = [(round(x * 20), round(y * 20)) for x, y in pts]
        n = swf.signed_bits(*pts[0]); w.unsigned(0, 1); w.unsigned(0b01101, 5)   # line style, fill 1, move
        w.unsigned(n, 5)
        for k in pts[0]: w.unsigned(k & ((1 << n) - 1), n)
        w.unsigned(i, fb); w.unsigned(lines.index(polygons[i - 1]) + 1 if line else 0, lb)
        for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
            dx, dy = x1 - x0, y1 - y0; n = max(2, swf.signed_bits(dx, dy))
            w.unsigned(0b11, 2); w.unsigned(n - 2, 4); w.unsigned(1, 1)
            for k in (dx, dy): w.unsigned(k & ((1 << n) - 1), n)
    w.unsigned(0, 6)
    return swf.tag(32, struct.pack('<H', char) + head + styles + w.bytes())

def suitcase():
    """DefineShape of an 80 x 80 piece of the texture, as the game's own tab pictures; movies.c fills in the texture's id."""
    size = bytes.fromhex('60003200003200'); edges = bytes.fromhex('10158c80c81e89c0e99c0e8640e9640000')
    fill = b'\x42\0\0' + swf.write_matrix(((20 << 16, 20 << 16), None, (-CASE_AT[0] * 20, -CASE_AT[1] * 20)))
    return swf.tag(2, struct.pack('<H', SUITCASE) + size + b'\x01' + fill + b'\0' + edges)

def tint(rgb):
    """CXFORMWITHALPHA that multiplies."""
    v = [round(k * 256) for k in (*rgb, 1)]; n = swf.signed_bits(*v); w = swf.Writer(); w.unsigned(0b01, 2); w.unsigned(n, 4)
    for k in v: w.unsigned(k & ((1 << n) - 1), n)
    return w.bytes()

CHECK = [(0, 19), (7, 12), (15, 20), (34, 0), (41, 7), (15, 34)]
def movie_data():
    x = LEFT - SLOT[0] * SCALE
    source = (HERE / 'menus.c').read_text(encoding='utf-8')
    assert f'#define PREVIEW_X {x:.2f} ' in source, f'PREVIEW_X should be {x:.2f}'
    assert f'#define TAB_FRAME {TAB_FRAME} ' in source
    m = ((round(SCALE * 65536),) * 2, None, (round((x - 4000) * 20), round((TOP - SLOT[1] * SCALE) * 20)))
    tags = {'next_item_place': swf.tag(26, bytes([0x26]) + struct.pack('<HH', DEPTH, NEXT_ITEM) + swf.write_matrix(m) + b'NextItem\0'),
            'mark_shape': polygon_shape(MARK, [((214, 170, 84, 34), None, 0, [(2, 2), (793, 2), (793, 89), (2, 89)]),
                                               ((236, 196, 104, 255), (20, 14, 6, 230), 3, [(x + 738, y + 9) for x, y in CHECK])], (0, 0, 795, 92)),
            'suitcase_shape': suitcase(),
            'suitcase_place': swf.tag(26, bytes([0x0b]) + struct.pack('<HH', 1, SUITCASE) + tint(CASE_TINT)),
            'tenth_tab': swf.tag(26, bytes([0x26]) + struct.pack('<HH', 4, 0) + swf.write_matrix((None, None, (round(TAB_X * 20), 0))) + b'Item_0_9\0'),
            'mark_place': swf.tag(26, bytes([0x06]) + struct.pack('<HH', 1, MARK) + swf.write_matrix((None, None, (0, 0))))}
    at = {'SUITCASE_TEXTURE_AT': tags['suitcase_shape'].index(b'\x42\0\0') + 1, 'TENTH_CELL_AT': 5}
    assert len(tags['tenth_tab']) < 2 + 63                # a short tag: header, flags, depth, then the character
    return f'enum {{ NEXT_ITEM = {NEXT_ITEM}, TAB_FRAME = {TAB_FRAME}, ' + ', '.join(f'{k} = {v}' for k, v in at.items()) + ' };\n' + ''.join(f'static const u8 {n}[] = {{{",".join(map(str, d))}}};\n' for n, d in tags.items())

if __name__ == '__main__':
    writes = patch_writes()
    check(writes)
    write_xml(writes, out / (NAME + '.xml'))
    print(f'wrote {out / (NAME + ".xml")}: ' + ', '.join(f'{n} {len(p)}' for (n, _), p in zip(PATCHES, writes)))
