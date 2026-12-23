#!/usr/bin/env python3
"""Check LiveSupport 2F222A -> 304C50 -> 2F4990 and its first transform boundary."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess
import tempfile

import native_frame_misc_replacements as misc
import native_object_motion_tail_replacements as motion
from validate_native_collection_polygon_tu15 import ROOT, STORAGE
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha

SUPPORT = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_frame_record_view_tests.cpp'
RUNTIME = ROOT / 'src/physics/runtime'
DATA, SP, FS = 0x61000000, 0x62000800, 0x61000f00
REGIONS = ((0x48c000, 4096), (DATA, 4096), (SP & ~4095, 4096))


def extract(work):
    raw = SUPPORT.read_text()
    if not misc.admitted(raw, '304c50'):
        raise ValueError('Unpinned 304C50')
    if '2f20f0' not in motion.install(raw, raw)[1]:
        raise ValueError('Missing LiveSupport caller')
    route = 'case 0x304c50u:run_304c50(s);return;'
    for original, changed in ((route, route.replace('304c50(s)', '2f4990(s)')),
                              ('instruction(0x304c7au)', 'instruction(0x304c7bu)'),
                              ('instruction(0x2f49e9u)', 'instruction(0x2f49eau)')):
        if raw.count(original) != 1:
            raise ValueError('Missing record mutation anchor ' + original)
        modified = raw.replace(original, changed)
        if '2f20f0' in motion.install(modified, modified)[1]:
            raise ValueError('Record shortcut bound after change to ' + original)
    bodies = {}
    for name in ('2f20f0', '2f4990'):
        body = motion.body(raw, name)
        if not body or hashlib.sha256(body[0].encode()).hexdigest() != motion.PINS[name]:
            raise ValueError('Unpinned ' + name)
        bodies[name] = body[0]
    parent = bodies['2f20f0']
    start = parent.index('if(s.services.instruction){s.services.instruction(0x2f2222u);')
    end = parent.index('if(s.services.instruction){s.services.instruction(0x2f222cu);', start)
    (work / 'record.inc').write_text(bodies['2f4990'] + '\n' + misc.body(raw, '304c50')[0] +
                                    '\nvoid agent_site(WorldState &s) {\n' + parent[start:end] + '}\n')


def cases():
    rng = random.Random(0x304c50)
    word = lambda: rng.getrandbits(32)
    for n in range(128):
        pages = {p: bytearray(rng.randbytes(size)) for p, size in REGIONS}

        def put(address, *values):
            struct.pack_into('<' + 'I' * len(values), pages[address & ~4095], address & 4095, *values)

        # Leave motion pointers unmapped so the first genuine child call is
        # always observable, independently of the relative-transform grant.
        put(0x48c974, DATA + 0x800, DATA + 0x800 - (n & 1) * 12)
        put(SP + 0x30, DATA + 0x100, word(), 0x51000000 + n * 128)
        put(DATA, DATA + 0x200, word(), 0x52000000 + n * 128)
        put(DATA + 0x100, DATA + 0x180)
        put(DATA + 0x180 + 0x18, 0x777710)
        put(DATA + 0x180 + 0x14, 0x777730)
        put(DATA + 0x20c, DATA + 0x280)
        put(DATA + 0x280, DATA + 0x300, word(), word(), DATA + 0x400)
        put(DATA + 0x330, 0x777720)
        gp = [0x304c50, DATA, word(), DATA + 0x500, SP, word(), word(), word()]
        yield dict(id=n, name=f'record-{n}', entry=0x2f2222, stop_before_entries=[0x2f499d],
                   max_steps=128, gp=gp, eflags=0x202 | (word() & 0x8d5),
                   xmm=[[word() for _ in range(4)] for _ in gp], live_x87=[], matrix=0, source=0,
                   before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n//2 % 4) << 10), n & 63,
                              0x1f80 | ((n//2 % 4) << 13) | (n & 63) | (0x8040 if n & 16 else 0)],
                   banks=[dict(address=p, before=b.hex()) for p, b in pages.items()])


def physical(image, work):
    # Linux's i386 harness has no Xbox FS base. Run two unmodified CPU
    # intervals and check the three link instructions in the pinned full
    # source comparison. Never count that bridge as hardware execution.
    def observe(rows, name):
        folder = work / name
        folder.mkdir()
        return physical_original(image, rows, folder, entries=(0x2f20f0, 0x304c50, 0x2f4990),
                                 regions=REGIONS, capture_boundary_x87=True)

    def stores(result, stop, count, n):
        if (result['id'] != n or not result['completed'] or result['stopped_at'] != stop or
                len(result['writes']) != count or result['boundary_x87']):
            raise ValueError('Unexpected record interval')
        return [[w['instruction'], w['address'], w['before'], w['written']] for w in result['writes']]

    link_code = image.read(0x2f499d, 14)
    if link_code != bytes.fromhex('64a1000000005064892500000000'):
        raise ValueError('Exception registration changed')
    rows = list(cases())
    first, proof1 = observe(rows, 'before-fs')
    continuation = []
    for row, end in zip(rows, first['cases'], strict=True):
        written = stores(end, 0x2f499d, 17, row['id'])
        pages = {b['address']: bytearray.fromhex(b['after']) for b in end['banks']}
        previous, = struct.unpack_from('<I', pages[DATA], FS - DATA)
        gp = list(end['boundary_gp'])
        if gp[4] != SP - 72:
            raise ValueError('Wrong pre-registration ESP')
        gp[0], gp[4] = previous, gp[4] - 4
        for pc, address, value in ((0x2f49a3, gp[4], previous), (0x2f49a4, FS, gp[4])):
            page, i = pages[address & ~4095], address & 4095
            before = page[i:i + 4].hex()
            struct.pack_into('<I', page, i, value)
            written.append([pc, address, before, page[i:i + 4].hex()])
        continuation.append(dict(row, entry=0x2f49ab, stop_before_entries=[0x2e4550],
                                 gp=gp, eflags=end['boundary_eflags'], xmm=end['boundary_xmm'],
                                 before_fp=end['after_fp'],
                                 banks=[dict(address=p, before=b.hex()) for p, b in pages.items()]))
        row['writes'] = written
    second, proof2 = observe(continuation, 'after-fs')
    for row, end in zip(rows, second['cases'], strict=True):
        row['writes'].extend(stores(end, 0x2e4550, 6, row['id']))
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'],
                   final_fp=end['after_fp'], final_eflags=end['boundary_eflags'])
    return rows, dict(before_fs=proof1, after_fs=proof2, hardware_stores=len(rows)*23,
                      registration_stores=len(rows)*2, fs_instructions_checked_in_source=[0x2f499d, 0x2f49a3, 0x2f49a4],
                      cases_sha256=hashlib.sha256(json.dumps(rows, sort_keys=True).encode()).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the original English TU1.5 executable')
    files = [Path(__file__), TEST, TEST.with_name('native_tu15_motion_transfer_common.hpp'), SUPPORT,
             ROOT / 'src/runtime/source_runtime_write_protection.inc', ROOT / 'tools/validate_native_tu15_prt_helpers.py',
             Path(motion.__file__), Path(misc.__file__), *STORAGE]
    files.extend(RUNTIME / ('native_tu15_' + name + '.hpp') for name in (
        'child_agents', 'child_agents_systems', 'object_motion_tail', 'object_collision_pairs', 'frame_inputs',
        'motion_call', 'frame_tick', 'frame_collection',
        'frame_pair_cache', 'frame_pair_cache_kernel', 'frame_record_view', 'record_view', 'record_view_systems'))
    def hashes():
        return {str(p.relative_to(ROOT)): sha(p) for p in files}
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as tmp:
        work = Path(tmp)
        report = dict(source_sha256=hashes(), scratch=tmp, xbe_sha256=PIN, sanitizers=args.sanitizers,
                      retained_large_artifacts=[], modes={})
        extract(work)
        report['rejected_mutations'] = ['live_dispatch', '304c50', '2f4990']
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        binary, fixture = work / 'check', work / 'cases.json'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Wno-ignored-attributes',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + tmp, str(TEST),
                   *map(str, STORAGE), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        report['command'] = command
        subprocess.run(command, check=True, timeout=480)
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        for switch in ('', 'REFERENCE_FRAME_RECORD_VIEWS', 'REFERENCE_RECORD_VIEW', 'VERIFY_RECORD_VIEW',
                       'REFERENCE_CHILD_AGENTS', 'VERIFY_CHILD_AGENTS', 'REFERENCE_OBJECT_MOTION_TAIL',
                       'VERIFY_OBJECT_MOTION_TAIL', 'REFERENCE_FRAME_PAIR_CACHE'):
            env = {**clean, 'HALO2_NATIVE_FRAME_TICK_STATS': '1'}
            if switch:
                env['HALO2_' + switch] = '1'
            run = subprocess.run([binary, fixture, 'off' if switch else 'direct'], timeout=180,
                                 capture_output=True, text=True, env=env)
            if run.returncode:
                raise ValueError(f'{switch or "direct"}: {run.stderr[-2000:]}')
            report['modes'][switch or 'direct'] = json.loads(run.stdout)
        if hashes() != report['source_sha256']:
            raise ValueError('Record inputs changed during comparison')
        print(report['modes']['direct'])
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
