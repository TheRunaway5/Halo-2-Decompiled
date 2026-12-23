#!/usr/bin/env python3
"""Compare native BF050, BF0C0 and BFF20 transfers with i386 caller entries and checked World owners."""
import argparse
import json
import os
from pathlib import Path
import random
import re
import subprocess
import tempfile

from validate_native_tu15_prt_helpers import PIN, physical_original
from validate_native_object_scalar_transfer_tu15 import ROOT, STATS, UNITS, Xbe, sha

TEST = 'tests/native_tu15_node_rebuild_transfer_tests.cpp'
WORLD = 'src/physics/physics_live_world_tu15.cpp'
HEADERS = tuple(f'src/physics/runtime/native_tu15_{name}.hpp' for name in
                ('node_rebuild_transfer', 'node_rebuild_transfer_kernel', 'presented_placement',
                 'object_motion_update', 'object_tick', 'move_nodes_transfer', 'move_nodes_transfer_kernel',
                 'motion_transfer_policy', 'object_subtree', 'object_subtree_systems', 'required_owner_policy'))
REFERENCE = 'HALO2_REFERENCE_FRAME_NODE_REBUILD'


def bindings(scratch):
    source = (ROOT / WORLD).read_text()

    def part(start, stop):
        pos = source.index(start)
        return source[pos:source.index(stop, pos)]

    # Keep the three node owners, including the original stack checks,
    # resource requests and RET 4. No presentation codec for these sites.
    fragments = [
        part('    template<class Parent>\n    static SourcePhysicsWorldRuntimeAbi node_parent_packet',
             '    // Differential and body-only publication'),
        part('    template<class Parent,class Update>\n    void with_node_havok', '#ifdef HALO2_NATIVE_FRAME_TICK'),
        part('    template<class Parent>\n    void node_rebuild_from_parent', '#endif'),
        part('    void node_rebuild_native(', '        } else if(c.target==0x1d5840u)').replace(
            'node_rebuild_native(', 'checked_owner('),
        '        }\n',
        part('        a.x87_status=arithmetic.status;control.mxcsr=arithmetic.mxcsr;a.floating_point=control;\n        const auto pops=',
             '    void node_rebuild_call(')]
    world = scratch / 'world_node_bindings.inc'
    world.write_text(''.join(fragments))
    return sha(world)


def physical(image, directory):
    call = image.read(0xb959c, 5)
    if call[0] != 0xe8 or 0xb95a1 + int.from_bytes(call[1:], 'little', signed=True) != 0xbf050:
        raise ValueError('Unexpected TU1.5 B959C target')
    rng = random.Random(0xb959c)
    rows = []
    base, sp = 0x600ef000, 0x600eff90
    for n in range(96):
        obj = (rng.getrandbits(16) << 16) | (0, 1, 31, 65535)[n % 4]
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[3] &= 0xffffff00
        gp[4] = sp
        bank = bytearray(8192)
        bank[sp-base+0x18:sp-base+0x1c] = obj.to_bytes(4, 'little')
        bank[sp-base+0x2c] = 1
        rows.append(dict(id=n, name=f'node-transfer-{n}', entry=0xb9573, object=obj,
                         gp=gp, eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10),
                                    0x4100 | ((n % 8) << 11), 0x1f80 | ((n % 4) << 13) | (n & 63)],
                         live_x87=[], matrix=0, source=0, max_steps=24,
                         stop_before_entries=[0xbf050], banks=[dict(address=base, before=bank.hex())]))
    result, proof = physical_original(image, rows, directory, entries=(0xb9460, 0xbf050), regions=((base, 8192),),
        trace_calls=[dict(entry=0xb959c, arguments=0, gp=True, xmm=True)], trace_extended=True,
        preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != 0xbf050
                or [c['entry'] for c in end['calls']] != [0xb959c]
                or end['boundary_gp'][1] != row['object'] or end['boundary_gp'][4] != sp - 8):
            raise ValueError('Missing original BF050 entry ' + row['name'])
        writes = [[w['instruction'], w['address'], int.from_bytes(bytes.fromhex(w['written']), 'little')]
                  for w in end['writes']]
        if (writes != [[0xb959b, sp - 4, row['object']], [0xb959c, sp - 8, 0xb95a1]] or
                any(w['before'] != '00000000' for w in end['writes'])):
            raise ValueError('Original B959C frame mismatch')
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=writes)
        del row['banks']
    proof.update(scope='B9573 through BF050 entry', ordered_stores=len(rows) * 2)
    return rows, proof


def move_physical(image, directory):
    rows, rng = [], random.Random(0xbe850)
    base, sp = 0x600ef000, 0x600eff90
    table = [(0xbe883, 0xbe892, 0xbf0c0), (0xbe939, 0xbe941, 0xbff20)]
    for n in range(96):
        for entry, site, target in table:
            call = image.read(site, 5)
            if call[0] != 0xe8 or site + 5 + int.from_bytes(call[1:], 'little', signed=True) != target:
                raise ValueError(f'Unexpected TU1.5 {site:x} target')
            bank = bytearray(8192)
            obj = (rng.getrandbits(16) << 16) | (0, 1, 31, 65535)[n % 4]
            gp = [rng.getrandbits(32) for _ in range(8)]
            gp[4:] = [sp, base+0x280, base+0x380, obj]
            bank[0x283] = n % 7
            bank[0x440] = rng.getrandbits(8)
            rows.append(dict(id=len(rows), name=f'move-{site:x}-{n}', entry=entry, object=obj, gp=gp,
                             site=site, target=target, header=bank[0x283], flags=bank[0x440],
                             eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                             xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                             before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10),
                                        0x4100 | ((n % 8) << 11), 0x1f80 | ((n % 4) << 13) | (n & 63)],
                             live_x87=[], matrix=0, source=0, max_steps=16,
                             stop_before_entries=[target], banks=[dict(address=base, before=bank.hex())]))
    result, proof = physical_original(image, rows, directory, entries=(0xbe850, 0xbf0c0, 0xbff20),
        regions=((base, 8192),), trace_calls=[dict(entry=site, arguments=0, gp=True, xmm=True)
                                              for _, site, _ in table],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        site = row['site']
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != row['target'] or [c['entry'] for c in end['calls']] != [site]
                or end['boundary_gp'][7] != row['object'] or end['boundary_gp'][4] != sp - 8):
            raise ValueError('Missing original move call ' + row['name'])
        expected = [[site - 1, sp - 4, row['object']], [site, sp - 8, site + 5]]
        if site == 0xbe941:
            expected.insert(0, [0xbe939, base+0x440, row['flags'] & 0xfb])
        writes = [[w['instruction'], w['address'], int.from_bytes(bytes.fromhex(w['written']), 'little')]
                  for w in end['writes']]
        if writes != expected or any(w['before'] != '00000000' for w in end['writes'][-2:]):
            raise ValueError('Original move frame mismatch')
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=writes)
        del row['banks']
    proof.update(scope='BE883 to BF0C0 and BE939 to BFF20 entry',
                 ordered_stores=sum(len(r['writes']) for r in rows))
    return rows, proof


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--move-nodes', action='store_true', help='Test the BE850 matrix and bounds calls')
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the original TU1.5 executable')
    sources = (TEST, WORLD, 'tests/native_tu15_motion_transfer_common.hpp',
               *UNITS[:3], *HEADERS, 'include/halo2/source_runtime_write_protection.hpp',
               'src/runtime/source_runtime_write_protection.inc', 'tools/validate_native_node_rebuild_transfer_tu15.py')
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        report = dict(source_sha256={path: sha(ROOT / path) for path in sources}, scratch=work,
                      retained_large_artifacts=[], sanitizers=args.sanitizers,
                      scope=('BE850' if args.move_nodes else 'B959C') +
                            ' physical callers and checked World bindings with a controlled node callback')
        report['world_bindings_sha256'] = bindings(scratch)
        rows, report['physical'] = (move_physical if args.move_nodes else physical)(Xbe(args.xbe), scratch)
        fixture, binary = scratch / 'cases.json', scratch / 'check'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-O1' if args.sanitizers else '-O3', '-fno-fast-math',
                   '-frounding-math', '-ffp-contract=off', '-ffunction-sections', '-fdata-sections',
                   '-Wl,--gc-sections', '-pthread', '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'),
                   '-I' + work, *(str(ROOT / path) for path in (TEST, *UNITS[:3])), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        report['compiler_command'] = command
        subprocess.run(command, check=True, timeout=300)
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        control = 'HALO2_REFERENCE_MOVE_NODES' if args.move_nodes else REFERENCE
        modes = [('direct', {}), ('ordinary', {control: '1'})]
        if args.move_nodes:
            modes.extend([('subtree', {'HALO2_REFERENCE_OBJECT_SUBTREE': '1'}),
                          ('verify', {'HALO2_VERIFY_OBJECT_SUBTREE': '1'}),
                          ('tick', {'HALO2_REFERENCE_OBJECT_TICK': '1'}),
                          ('literal', {'HALO2_REFERENCE_LITERAL_INSTRUCTIONS': '1'})])
        for mode, opt in modes:
            result = subprocess.run([binary, fixture, mode], timeout=120, capture_output=True, text=True,
                                    env={**clean, STATS: '1', **opt})
            if result.returncode:
                raise RuntimeError(result.stderr[-4000:])
            detail = report[mode] = json.loads(result.stdout)
            if detail['physical'] != len(rows) or not detail['nested_callbacks']:
                raise RuntimeError('Missing physical comparison or nested-node coverage')
            if mode == 'direct':
                label = 'move nodes' if args.move_nodes else 'node rebuild'
                match = re.fullmatch('Native ' + label + r': ((?:[a-z_]+=\d+\s*)+)', result.stderr)
                if not match:
                    raise RuntimeError('Missing rebuild counters ' + result.stderr)
                c = report['statistics'] = {k: int(v) for k, v in re.findall(r'([a-z_]+)=(\d+)', match[1])}
                success = c['matrices'] + c['bounds'] if args.move_nodes else c['placement'] + c['motion']
                if args.move_nodes:
                    if c['calls'] != success + c['declined'] + c['faults'] or c['changed'] > c['bounds']:
                        raise RuntimeError('Move accounting mismatch')
                elif c['calls'] != success:
                    raise RuntimeError('Rebuild call count mismatch')
                if (c['stores'] != 2 * detail['admissions']
                        or success + c['faults'] != detail['admissions'] or c['faults'] != detail['direct_faults']
                        or not all(c.values())):
                    raise RuntimeError('Rebuild accounting mismatch')
            elif detail['admissions'] or result.stderr:
                raise RuntimeError('Opt-out retained direct rebuild work')
        after = {path: sha(ROOT / path) for path in sources}
        if bindings(scratch) != report['world_bindings_sha256']:
            raise ValueError('Live node owner changed during validation')
        if any(after[path] != report['source_sha256'][path] for path in sources if path != WORLD):
            raise ValueError('Node transfer source changed during validation')
        report['world_after_sha256'] = after[WORLD]
        report['passed'] = True
        if args.report:
            args.report.parent.mkdir(parents=True, exist_ok=True)
            args.report.write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps({k: report[k] for k in ('direct', 'ordinary', 'statistics')}))


if __name__ == '__main__':
    main()
