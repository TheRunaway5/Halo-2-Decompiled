#!/usr/bin/env python3
"""Check 168D55 and both 16B7F5 callers against TU1.5 i386 and the checked World service."""
import argparse
import json
import os
from pathlib import Path
import random
import re
import subprocess
import tempfile

from validate_native_node_rebuild_transfer_tu15 import ROOT, WORLD, STATS, UNITS, Xbe, sha, PIN, physical_original

TEST = 'tests/native_tu15_first_person_transfer_tests.cpp'
UNITS = (*UNITS[:3], 'src/assets/cache.cpp', 'src/gameplay/animation/source_first_person_action_tu15.cpp',
         'src/gameplay/objects/raw_datum_pool_identity.cpp')
HEADERS = tuple(f'src/physics/runtime/native_tu15_{name}.hpp' for name in
                ('node_rebuild_transfer', 'node_rebuild_transfer_kernel', 'motion_transfer_policy',
                 'first_person_transfer', 'first_person_transfer_kernel', 'frame_callbacks',
                 'frame_world_queries', 'object_tick', 'required_owner_policy'))
SITES = ((0x168d52, 0x168d55, 0x169c46), (0x16b7e4, 0x16b7f5, 0x169863))


def world_bindings(scratch):
    source = (ROOT / WORLD).read_text()

    def part(start, stop):
        pos = source.index(start)
        return source[pos:source.index(stop, pos)]

    # Instantiate the actual checked and direct bindings in the same fixture.
    # Only the terminal factory, resource and external game callbacks are doubles.
    fragments = [
        part('    template<class Parent>\n    static SourcePhysicsWorldRuntimeAbi node_parent_packet',
             '    // Differential and body-only publication'),
        part('    template<class Parent,class Update>\n    void with_node_animation', '#endif'),
        part('    template<class Parent,class Update>\n    void with_first_person_residuals',
             '    void node_rebuild_native('),
        part('    void node_rebuild_native(', '        if(c.target==0xbf0c0u)').replace(
            'node_rebuild_native(', 'checked_owner('),
        '        ',
        part('if(c.target==0x16a4ddu || c.target==0x169c46u || c.target==0x16ad45u || c.target==0x169863u)',
             '        } else {\n            // BFB90:'),
        '        }\n',
        part('        a.x87_status=arithmetic.status;control.mxcsr=arithmetic.mxcsr;a.floating_point=control;\n        const auto pops=',
             '    void node_rebuild_call(')]
    path = scratch / 'world_first_person_bindings.inc'
    path.write_text(''.join(fragments))
    return sha(path)


def physical(image, directory):
    base, sp = 0x600ef000, 0x600eff90
    rows = []
    rng = random.Random(0x168d55)
    for entry, site, target in SITES:
        call = image.read(site, 5)
        if call[0] != 0xe8 or site + 5 + int.from_bytes(call[1:], 'little', signed=True) != target:
            raise ValueError(f'Unexpected TU1.5 {site:x} target')
        sync = site == 0x168d55
        for n in range(64):
            gp = [rng.getrandbits(32) for _ in range(8)]
            gp[4:6] = [sp, sp + (24 if sync else 4)]
            bank = bytearray(8192)
            key = (0, 1, 0xfffffffe, 0xffff8000, 0x7fffffff, 0x80000000, rng.getrandbits(32), 0x321)[n % 8]
            stop = (rng.getrandbits(24) << 8) | (0, 1, 128, 255)[n % 4]
            user, slot = n % 4, (n >> 2) % 2
            words = {20: user} if sync else {0: key, 12: user, 16: stop, 20: slot}
            for offset, value in words.items():
                begin = sp - base + offset
                bank[begin:begin+4] = value.to_bytes(4, 'little')
            # At 16B7E4, ESP still names [EBP-4] (the saved key).
            # The common observer seeds [ESP] from return_pc after the banks.
            rows.append(dict(id=len(rows), name=f'first-person-{site:x}-{n}', seed=n, entry=entry, site=site,
                             return_pc=0 if sync else key,
                             target=target, gp=gp, key=key, user=user, slot=slot, stop=stop,
                             eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                             xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                             before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10),
                                        0x4100 | ((n % 8) << 11), 0x1f80 | ((n % 4) << 13) | (n & 63)],
                             live_x87=[], matrix=0, source=0, max_steps=12,
                             stop_before_entries=[target], banks=[dict(address=base, before=bank.hex())]))
    result, proof = physical_original(image, rows, directory, entries=(0x168ca1, 0x16b736, 0x169c46, 0x169863),
        regions=((base, 8192),), trace_calls=[dict(entry=site, arguments=0, gp=True, xmm=True)
                                              for _, site, _ in SITES],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        site = row['site']
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != row['target'] or [c['entry'] for c in end['calls']] != [site]
                or (site == 0x16b7f5 and end['boundary_gp'][0] != row['key'])):
            raise ValueError('Missing original first-person entry ' + row['name'])
        expected = ([[0x168d52, sp - 4, row['user']], [site, sp - 8, site + 5]] if site == 0x168d55 else
                    [[0x16b7ec, sp - 4, row['stop']], [0x16b7ef, sp - 8, row['slot']],
                     [0x16b7f2, sp - 12, row['user']], [site, sp - 16, site + 5]])
        writes = [[w['instruction'], w['address'], int.from_bytes(bytes.fromhex(w['written']), 'little')]
                  for w in end['writes']]
        if writes != expected or any(w['before'] != '00000000' for w in end['writes']):
            raise ValueError(f'Original {site:x} frame mismatch {writes!r}')
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=writes)
        del row['banks']
    proof.update(scope='168D52 to 169C46 and 16B7E4 to 169863 entry',
                 ordered_stores=sum(len(r['writes']) for r in rows))
    return rows, proof


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the original TU1.5 executable')
    sources = (TEST, WORLD, 'tests/native_tu15_motion_transfer_common.hpp', *UNITS, *HEADERS,
               'src/gameplay/players/native_tu15_player_weapon_sync.hpp', 'src/gameplay/players/native_tu15_player_weapon_sync_systems.hpp',
               'src/gameplay/weapons/native_tu15_first_person_activity.hpp', 'src/gameplay/units/native_tu15_frame_death_inventory.hpp',
               'include/halo2/native_object_factory_nodebuild_tu15.hpp', 'include/halo2/source_first_person_action_tu15.hpp', 'src/gameplay/weapons/native_tu15_weapon_reload.hpp',
               'src/physics/runtime/physics_world_runtime_internal.hpp', 'src/physics/runtime/physics_contact_runtime_internal.hpp',
               'include/halo2/source_runtime_write_protection.hpp', 'tools/validate_native_tu15_prt_helpers.py',
               'src/runtime/source_runtime_write_protection.inc', 'tools/validate_native_node_rebuild_transfer_tu15.py',
               'tools/validate_native_first_person_transfer_tu15.py')
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        report = dict(source_sha256={path: sha(ROOT / path) for path in sources}, scratch=work,
                      retained_large_artifacts=[], sanitizers=args.sanitizers,
                      scope='168D55 and 16B7F5 caller sequences and World bindings with controlled terminal callbacks')
        report['world_bindings_sha256'] = world_bindings(scratch)
        rows, report['physical'] = physical(Xbe(args.xbe), scratch)
        fixture, binary = scratch / 'cases.json', scratch / 'check'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-Werror',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + work,
                   *(str(ROOT / path) for path in (TEST, *UNITS)), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        report['compiler_command'] = command
        subprocess.run(command, check=True, timeout=300)
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        modes = [('direct', ''), ('ordinary', 'HALO2_REFERENCE_FRAME_FIRST_PERSON'),
                 ('rebuild', 'HALO2_REFERENCE_FRAME_NODE_REBUILD'), ('literal', 'HALO2_REFERENCE_LITERAL_INSTRUCTIONS'),
                 ('translated', 'HALO2_REFERENCE_FIRST_PERSON_UPDATE_TU15'),
                 ('sync', 'HALO2_REFERENCE_PLAYER_WEAPON_SYNC'), ('verify_sync', 'HALO2_VERIFY_PLAYER_WEAPON_SYNC'),
                 ('callbacks', 'HALO2_REFERENCE_FRAME_CALLBACKS')]
        for mode, key in modes:
            result = subprocess.run([binary, fixture, mode], timeout=120, capture_output=True, text=True,
                                    env={**clean, STATS: '1', **({key: '1'} if key else {})})
            if result.returncode:
                raise RuntimeError(result.stderr[-4000:])
            detail = report[mode] = json.loads(result.stdout)
            if detail['physical'] != len(rows) * 3 // 2 or not all(detail[k] for k in ('nested_callbacks', 'sampler', 'resumes')):
                raise RuntimeError('Missing physical comparison, animation sampling, resume or nested first-person coverage')
            if detail['admissions']:
                match = re.fullmatch(r'Native first person callers: ((?:[a-z_]+=\d+\s*)+)', result.stderr)
                if not match:
                    raise RuntimeError('Missing first-person counters ' + result.stderr)
                c = detail['statistics'] = {k: int(v) for k, v in re.findall(r'([a-z_]+)=(\d+)', match[1])}
                total = sum(c[k] for k in ('update', 'activity', 'inventory'))
                if (total != c['calls'] or c['stores'] != detail['direct_stores'] or
                        total != detail['admissions'] or c['faults'] != detail['direct_faults'] or
                        c['declined'] != detail['declined'] or (mode == 'direct' and not all(c.values()))):
                    raise RuntimeError('First-person caller accounting mismatch')
            elif result.stderr:
                raise RuntimeError('Opt-out retained direct first-person work')
        after = {path: sha(ROOT / path) for path in sources}
        if world_bindings(scratch) != report['world_bindings_sha256']:
            raise ValueError('Live first-person owner changed during validation')
        if any(after[path] != report['source_sha256'][path] for path in sources if path != WORLD):
            raise ValueError('First-person transfer source changed during validation')
        report['world_after_sha256'] = after[WORLD]
    report['passed'] = not scratch.exists()
    if not report['passed']:
        raise RuntimeError('First-person caller scratch directory remains')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k: report[k] for k in ('direct', 'ordinary')}))


if __name__ == '__main__':
    main()
