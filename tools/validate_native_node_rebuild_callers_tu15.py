#!/usr/bin/env python3
"""Exercise the five native BF050 caller adapters against physical i386 and checked World bindings."""
import argparse
import json
import os
from pathlib import Path
import random
import re
import subprocess
import tempfile

from validate_native_node_rebuild_transfer_tu15 import ROOT, WORLD, STATS, UNITS, Xbe, sha, PIN, physical_original, bindings

TEST = 'tests/native_tu15_node_rebuild_callers_tests.cpp'
HEADERS = tuple(f'src/physics/runtime/native_tu15_{name}.hpp' for name in
                ('node_rebuild_transfer', 'node_rebuild_transfer_kernel', 'motion_transfer_policy',
                 'device_update', 'device_update_systems', 'update_scale_service', 'update_service',
                 'update_attach', 'update_common', 'move_queries',
                 'frame_codec_kernel', 'object_tick', 'required_owner_policy'))
# First instruction, CALL, register containing the object at PUSH.
SITES = ((0x118081, 0x118096, 6), (0x10bdc2, 0x10bdc7, 0), (0xba294, 0xba295, 3),
         (0xb9756, 0xb9757, 6), (0xbb807, 0xbb808, 6))


def world_bindings(scratch):
    bindings(scratch)
    source = (ROOT / WORLD).read_text()
    begin = source.index('    void node_rebuild_from_device(')
    end = source.index('    template<class Parent>\n    void node_rebuild_from_parent', begin)
    path = scratch / 'world_node_bindings.inc'
    with path.open('a') as stream:
        stream.write(source[begin:end])
    return sha(path)


def physical(image, scratch):
    base, sp = 0x600ef000, 0x600eff90
    rows, rng = [], random.Random(0x118096)
    for entry, site, reg in SITES:
        call = image.read(site, 5)
        if call[0] != 0xe8 or site + 5 + int.from_bytes(call[1:], 'little', signed=True) != 0xbf050:
            raise ValueError(f'Unexpected TU1.5 {site:x} target')
        for n in range(48):
            obj = (rng.getrandbits(16) << 16) | (0, 1, 31, 65535)[n % 4]
            gp = [rng.getrandbits(32) for _ in range(8)]
            gp[4] = sp
            bank = bytearray(8192)
            if site == 0x118096:
                # 118081 reloads ESI and takes the moved branch on bit 2 of EBX.
                gp[3] |= 4
                bank[sp-base+0xdc:sp-base+0xe0] = obj.to_bytes(4, 'little')
            elif site == 0x10bdc7:
                bank[sp-base+0x30:sp-base+0x34] = obj.to_bytes(4, 'little')
            else:
                gp[reg] = obj
            rows.append(dict(id=len(rows), seed=n, site=site, name=f'rebuild-{site:x}-{n}', entry=entry,
                             object=obj, gp=gp, eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                             xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                             before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10),
                                        0x4100 | ((n % 8) << 11), 0x1f80 | ((n % 4) << 13) | (n & 63)],
                             live_x87=[], matrix=0, source=0, max_steps=12,
                             stop_before_entries=[0xbf050], banks=[dict(address=base, before=bank.hex())]))
    result, proof = physical_original(image, rows, scratch, entries=tuple(t[0] for t in SITES) + (0xbf050,),
        regions=((base, 8192),), trace_calls=[dict(entry=site, arguments=0, gp=True, xmm=True)
                                              for _, site, _ in SITES],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        site = row['site']
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged'] or
                end.get('stopped_at') != 0xbf050 or [c['entry'] for c in end['calls']] != [site] or
                end['boundary_gp'][4] != sp - 8 or end['boundary_x87'] or
                end['boundary_gp'][next(reg for _, pc, reg in SITES if pc == site)] != row['object']):
            raise ValueError('Missing original BF050 entry ' + row['name'])
        expected = [[site - 1, sp - 4, row['object'], 4], [site, sp - 8, site + 5, 4]]
        if site == 0x118096:
            expected = [[0x118090, sp - 4, row['object'], 4], [0x118091, sp + 0x13, 1, 1], expected[1]]
        writes = [[w['instruction'], w['address'], int.from_bytes(bytes.fromhex(w['written']), 'little'),
                   len(w['written']) // 2] for w in end['writes']]
        if writes != expected or any(int(w['before'], 16) for w in end['writes']):
            raise ValueError(f'Original {site:x} frame mismatch {writes}')
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=writes)
        del row['banks']
    proof.update(xbe_sha256=PIN, scope='five physical caller sequences through BF050 entry',
                 ordered_stores=sum(len(row['writes']) for row in rows))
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
    sources = (TEST, WORLD, 'tests/native_tu15_motion_transfer_common.hpp', *UNITS[:3], *HEADERS,
               'src/gameplay/objects/native_tu15_factory_completion.hpp', 'src/gameplay/weapons/native_tu15_weapon_reload.hpp',
               'src/physics/runtime/physics_world_runtime_internal.hpp', 'src/physics/runtime/physics_contact_runtime_internal.hpp',
               'include/halo2/source_runtime_write_protection.hpp', 'tools/validate_native_tu15_prt_helpers.py',
               'src/runtime/source_runtime_write_protection.inc', 'tools/validate_native_node_rebuild_transfer_tu15.py',
               'tools/validate_native_node_rebuild_callers_tu15.py')
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        report = dict(source_sha256={path: sha(ROOT / path) for path in sources}, scratch=work,
                      retained_large_artifacts=[], sanitizers=args.sanitizers,
                      scope='BF050 caller sequences and World bindings with controlled terminal callbacks')
        report['world_bindings_sha256'] = world_bindings(scratch)
        rows, report['physical'] = physical(Xbe(args.xbe), scratch)
        fixture, binary = scratch / 'cases.json', scratch / 'check'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-Werror',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + work,
                   *(str(ROOT / path) for path in (TEST, *UNITS[:3])), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        report['compiler_command'] = command
        subprocess.run(command, check=True, timeout=300)
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        modes = [('direct', ''), ('ordinary', 'HALO2_REFERENCE_FRAME_NODE_CALLERS'),
                 ('rebuild', 'HALO2_REFERENCE_FRAME_NODE_REBUILD'), ('literal', 'HALO2_REFERENCE_LITERAL_INSTRUCTIONS'),
                 ('devices', 'HALO2_REFERENCE_DEVICE_UPDATE'), ('verify_devices', 'HALO2_VERIFY_DEVICE_UPDATE'),
                 ('updates', 'HALO2_REFERENCE_UPDATE_COMMON'), ('verify_updates', 'HALO2_VERIFY_UPDATE_COMMON')]
        for mode, key in modes:
            result = subprocess.run([binary, fixture, mode], timeout=120, capture_output=True, text=True,
                                    env={**clean, STATS: '1', **({key: '1'} if key else {})})
            if result.returncode:
                raise RuntimeError(result.stderr[-4000:])
            detail = report[mode] = json.loads(result.stdout)
            if detail['physical'] != len(rows) or not all(detail[k] for k in ('nested_callbacks', 'sampler', 'resumes')):
                raise RuntimeError('Missing physical comparison, animation sampling, resume or nested-node coverage')
            if detail['admissions']:
                match = re.fullmatch(r'Native node rebuild callers: ((?:[a-z_]+=\d+\s*)+)', result.stderr)
                if not match:
                    raise RuntimeError('Missing rebuild counters ' + result.stderr)
                c = detail['statistics'] = {k: int(v) for k, v in re.findall(r'([a-z_]+)=(\d+)', match[1])}
                success = sum(c[k] for k in ('machine', 'device', 'factory', 'scale', 'attach'))
                if (success != c['calls'] or c['stores'] != 2 * detail['admissions'] or
                        success + c['faults'] != detail['admissions'] or c['faults'] != detail['direct_faults'] or
                        c['declined'] != detail['declined'] or (mode == 'direct' and not all(c.values()))):
                    raise RuntimeError('Rebuild caller accounting mismatch')
            elif result.stderr:
                raise RuntimeError('Opt-out retained direct rebuild work')
        after = {path: sha(ROOT / path) for path in sources}
        if world_bindings(scratch) != report['world_bindings_sha256']:
            raise ValueError('Live node owner changed during validation')
        if any(after[path] != report['source_sha256'][path] for path in sources if path != WORLD):
            raise ValueError('Node transfer source changed during validation')
        report['world_after_sha256'] = after[WORLD]
    report['passed'] = not scratch.exists()
    if not report['passed']:
        raise RuntimeError('Node caller scratch directory remains')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k: report[k] for k in ('direct', 'ordinary')}))


if __name__ == '__main__':
    main()
