"""Every mix of the switches, put together by the launcher's own code. test_switches.py BBPORT_FOLDER PATCH_FILE"""
import itertools, json, struct, sys, tempfile
from pathlib import Path
port, file = map(Path, sys.argv[1:3]); sys.argv = ['build.py', str(port), 'unused']
sys.path.insert(0, str(Path(__file__).resolve().parent)); import build; from build import patches
import contextlib, io
elf = (port / 'out/eboot.elf').read_bytes(); segments = patches.eboot_segments(elf); mixes = 0
sites = {h[0]: (bytes.fromhex(h[1]), h[4]) for h in build.HOOKS}
with tempfile.TemporaryDirectory() as t:
    folder = Path(t) / 'patches'; folder.mkdir(); (folder / file.name).write_bytes(file.read_bytes()); config = Path(t) / 'patches.json'
    found = patches.external_patches(folder); keys = [k for k, _, _ in found]
    assert keys == [f'{file.name}/{n}' for n, _ in build.PATCHES], keys
    assert [k for k, _, _ in patches.external_selection(found, config)] == keys      # all on without any setting
    for on in itertools.product((0, 1), repeat=len(keys)):
        config.write_text(json.dumps({'enabled': [k for k, x in zip(keys, on) if x], 'disabled': [k for k, x in zip(keys, on) if not x]}), encoding='utf-8')
        with contextlib.redirect_stdout(io.StringIO()): writes = patches.compile_external(patches.external_selection(found, config), segments)
        now = {}
        for o, d in writes: now.update(zip(range(o, o + len(d)), d))
        used = {f for f, x in enumerate(on) if x}; menus = bool(used & set(build.MENUS)); allowed = set()
        for at, (old, users) in sites.items():
            site = bytes(now.get(at + i, old[i]) for i in range(len(old))); allowed |= set(range(at, at + len(old)))
            if not users & used: assert site == old, (on, hex(at)); continue      # a feature that is off leaves no trace
            assert site[0] in (0xe8, 0xe9); to = at + 5 + struct.unpack_from('<i', site, 1)[0]
            a, b = build.SPRINT_CODE if users == {build.SPRINT} else build.MENU_CODE; assert a <= to < b and to in now, (on, hex(at))
        for a, b, here in ((*build.MENU_CODE, menus), (*build.SPRINT_CODE, build.SPRINT in used)):
            if here: allowed |= set(range(a, b))
            else: assert not any(a <= o < b for o in now)
        for f in build.MENUS:
            at = build.MENU_CODE[0] + 4 * f; mark = bytes(now.get(at + i, 0) for i in range(4)); assert (mark == build.SWITCHED_ON) == (f in used), (on, f)
        assert set(now) <= allowed, on; mixes += 1
print(mixes, 'mixes of', len(keys), 'switches: every one complete, nothing of a switched off feature left')
