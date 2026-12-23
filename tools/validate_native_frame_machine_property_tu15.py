#!/usr/bin/env python3
"""Check the native 10DE95 machine property path against both MapWorld and physical TU1.5."""
import argparse
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile

from validate_native_map_world_property_caller_frame_tu15 import ROOT, REGIONS, corpus, sha, PIN, Xbe, physical_original

TEST = 'tests/native_tu15_frame_machine_property_tests.cpp'
RUNTIME = ('src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
           'src/assets/cache_file_snapshot.cpp', 'src/rendering/effects/source_effect_compiled_symbols_tu15.cpp')
HEADERS = ('src/ui/mcc_frontend_string_ids.inc', 'include/halo2/source_effect_compiled_symbols_tu15.hpp',
           'src/physics/runtime/native_tu15_frame_inputs.hpp',
           'src/gameplay/objects/native_tu15_frame_machine_property.hpp',
           'src/gameplay/objects/native_tu15_object_type_query_source_frame.hpp',
           'src/gameplay/objects/native_tu15_map_world_property_caller_source_frame.hpp',
           'src/gameplay/objects/native_tu15_map_world_property_query_source_frame.hpp',
           'src/physics/runtime/native_tu15_frame_machine_property_kernel.hpp',
           'src/physics/runtime/native_tu15_motion_transfer_policy.hpp',
           'src/physics/runtime/native_tu15_required_owner_policy.hpp',
           'src/physics/runtime/physics_world_runtime_internal.hpp',
           'src/physics/runtime/physics_contact_runtime_internal.hpp',
           'src/physics/physics_live_world_tu15.cpp',
           'src/rendering/effects/source_object_function_symbols_tu15.inc',
           'src/runtime/source_runtime_write_protection.inc',
           'include/halo2/source_runtime_write_protection.hpp',
           'tools/validate_native_map_world_property_query_frame_tu15.py',
           'tools/validate_native_map_world_property_caller_frame_tu15.py')
SWITCHES = tuple('HALO2_' + key for key in (
    'REFERENCE_FRAME_MACHINE_PROPERTY', 'REFERENCE_OBJECT_TYPE_QUERY', 'REFERENCE_MAP_WORLD_PROPERTY_CALLER',
    'REFERENCE_MAP_WORLD_PROPERTY_QUERY', 'REFERENCE_FRAME_WORDS', 'REFERENCE_SCOPED_ACCESS',
    'REFERENCE_SOURCE_CALL_WORD_STORES', 'REFERENCE_SCALAR_STACK_POPS', 'REFERENCE_WARM_SCALAR_STORE',
    'REFERENCE_DIRECT_WRITE_FUSION', 'REFERENCE_SCALAR_VECTOR_READS', 'REFERENCE_LIVE_DISPATCH',
    'LIVE_DISPATCH_STATS', 'CENSUS_NATIVE_BRIDGES', 'REFERENCE_NATIVE_FRAME_TICK', 'REFERENCE_OBJECT_MOTION_TAIL',
    'VERIFY_OBJECT_MOTION_TAIL', 'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS',
    'INSTRUCTION_CENSUS'))


def physical(image, scratch):
    # Keep the existing extreme scalar, unordered and signed-zero corpus.
    # Start one instruction before the actual arguments at 10DE91.
    rows = corpus(image)
    sp = 0x62000880
    for row in rows:
        n = row['id']
        banks = {i['address']: bytearray.fromhex(i['before']) for i in row['banks']}
        st = banks[0x62000000]
        prior = row['gp'][4] - 0x62000000
        obj, name = struct.unpack_from('<II', st, prior + 4)
        scalar, active = 0x61003000 + (n & 3), 0x61003110
        struct.pack_into('<3I', st, sp & 4095, 0, 0, 0)
        struct.pack_into('<I', st, (sp & 4095) + 16, name)
        row.update(entry=0x10de8d, name=f'machine-property-{n}', live_x87=[], return_pc=0, matrix=0, source=0,
                   stop_before_entries=[0x10de97], max_steps=150)
        row['gp'][1], row['gp'][3], row['gp'][4] = 0x11e490, scalar, sp
        row['gp'][5], row['gp'][7] = obj, active
        row['eflags'] &= ~0x400
        row['before_fp'][1] = 0x4100 | ((n % 8) << 11)
        row['banks'] = [dict(address=b, before=banks[b].hex()) for b, _ in REGIONS]
    result, proof = physical_original(image, rows, scratch, entries=(0x10de40, 0x11e490, 0x1db800),
        regions=REGIONS, trace_calls=[dict(entry=pc, arguments=0, gp=True, xmm=True) for pc in (0x10de95, 0x11e4da)],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    counts = {6: 0, 9: 0, 11: 0}
    for row, end in zip(rows, result['cases'], strict=True):
        writes = [[w['instruction'], w['address'], w['before'], w['written']] for w in end['writes']]
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != 0x10de97 or end['boundary_gp'][4] != sp or len(writes) not in counts
                or [c['entry'] for c in end['calls']] != ([0x10de95] if len(writes) == 6 else [0x10de95, 0x11e4da])):
            raise ValueError('Missing original property call ' + row['name'])
        if [w[0] for w in writes[:6]] != [0x10de91, 0x10de92, 0x10de93, 0x10de94, 0x10de95, 0x11e4af]:
            raise ValueError('Wrong argument order')
        counts[len(writes)] += 1
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=writes)
    if not all(counts.values()):
        raise ValueError('Incomplete property modes')
    proof.update(scope='10DE8D through 11E490 with its 1DB800 child, stopping before 10DE97',
                 groups=counts, ordered_stores=sum(len(r['writes']) for r in rows))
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
    sources = (TEST, 'tests/native_tu15_motion_transfer_common.hpp', *RUNTIME, *HEADERS,
               'tools/validate_native_tu15_prt_helpers.py',
               'tools/validate_native_frame_machine_property_tu15.py')
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        report = dict(source_sha256={path: sha(ROOT / path) for path in sources}, scratch=work,
                      xbe_sha256=PIN, retained_large_artifacts=[], sanitizers=args.sanitizers)
        rows, report['physical'] = physical(Xbe(args.xbe), scratch)
        fixture, binary = scratch / 'cases.json', scratch / 'check'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + work,
                   *(str(ROOT / path) for path in (TEST, *RUNTIME)), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        report['compiler_command'] = command
        subprocess.run(command, check=True, timeout=420)
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        report['modes'] = {}
        for control in ('', *SWITCHES):
            result = subprocess.run([binary, fixture, 'control' if control else 'direct'], timeout=120,
                                    capture_output=True, text=True, env={**clean, 'HALO2_NATIVE_FRAME_TICK_STATS': '1',
                                                                       **({control: '1'} if control else {})})
            if result.returncode:
                raise RuntimeError(result.stderr[-4000:])
            detail = report['modes'][control or 'direct'] = json.loads(result.stdout)
            match = re.search(r'Native machine property: ((?:[a-z_]+=\d+\s*)+)', result.stderr)
            if control:
                if match or detail['accepted']:
                    raise RuntimeError('Machine callback survived ' + control)
            else:
                if not match or detail['physical'] != len(rows) or not detail['stops']:
                    raise RuntimeError('Missing physical, refusal or accounting coverage ' + result.stderr)
                c = detail['statistics'] = {k: int(v) for k, v in re.findall(r'([a-z_]+)=(\d+)', match[1])}
                direct = c['absent'] + c['unsupported'] + c['published']
                if (not all(c.values()) or direct != detail['accepted'] or
                        c['calls'] != direct + c['policy'] + c['inputs'] + c['writes'] or
                        c['stores'] != 6*c['absent'] + 9*c['unsupported'] + 11*c['published'] or
                        detail['compiled'] != len(rows) or detail['compiled_stores'] != detail['ordered'] or
                        c['stores'] != detail['ordered'] + detail['compiled_stores']):
                    raise RuntimeError('Machine property accounting mismatch')
        if {path: sha(ROOT / path) for path in sources} != report['source_sha256']:
            raise ValueError('Machine property source changed during validation')
    report['passed'] = not scratch.exists()
    if not report['passed']:
        raise RuntimeError('Machine property scratch directory remains')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['modes']['direct']))


if __name__ == '__main__':
    main()
