#!/usr/bin/env python3
"""Compare TU1.5 C0756 with both the active light factory and the original Xbox call."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import tempfile

import native_frame_misc_replacements as binding
import validate_native_object_scalar_transfer_tu15 as scalar
from validate_native_tu15_prt_helpers import PIN, physical_original

ROOT = scalar.ROOT
SHADOW = 'src/rendering/shadows/source_shadow_frame_tu15_generated.cpp'
WORLD = 'src/physics/physics_live_world_tu15.cpp'
TEST = 'tests/native_tu15_light_scalar_transfer_tests.cpp'
UNITS = (*scalar.UNITS, 'src/core/native_tu15_function_evaluation_extended.cpp',
         'src/core/native_tu15_function_curves.cpp', 'src/core/native_tu15_function_control_point.cpp',
         *(f'src/gameplay/objects/native_object_factory_{owner}_tu15.cpp'
           for owner in ('core', 'nodes', 'nodebuild', 'attachments', 'deviceanim')))
SOURCES = (*UNITS, WORLD, SHADOW, TEST, scalar.LIVE, scalar.NAMES,
           'include/halo2/source_runtime_write_protection.hpp', 'src/runtime/source_runtime_write_protection.inc',
           'tools/validate_native_light_scalar_transfer_tu15.py',
           'tools/validate_native_object_scalar_transfer_tu15.py',
           'tools/native_frame_misc_replacements.py',
           'src/gameplay/objects/native_tu15_object_scalar_transfer.hpp',
           *(f'src/rendering/shadows/native_tu15_{name}.hpp' for name in ('function_scale',
             'function_scale_systems', 'light_scalar_transfer', 'light_scalar_transfer_kernel')))


def cases(image):
    rows = scalar.cases(image)[:160]
    scales = (0x3f000000, 0x40000000, 0xc0000000, 0, 0x80000000, 1, 0x7fc01234, 0x7fa05678,
              0x7f800000, 0xff800000, 0x7f7fffff, 0x00800000, 0x3f666666)
    for n, row in enumerate(rows):
        banks = {b['address']: bytearray.fromhex(b['before']) for b in row['banks']}
        body, tag, functions, data = 0x1500, 0x1b00, 0x2600, banks[0x61000000]
        obj = int.from_bytes(data[0x448:0x44c], 'little')
        key = int.from_bytes(data[0x410:0x414], 'little')
        index = n % 5
        banks[0x46a000][0xd0:0xd4] = image.read(0x46a0d0, 4)
        data[tag + 0x98:tag + 0x9c] = (0x61000000 + functions).to_bytes(4, 'little')
        field = functions + index * 24 + 0x10
        data[field:field + 4] = key.to_bytes(4, 'little')
        data[tag + 2:tag + 4] = (0x200 if n % 3 else 0).to_bytes(2, 'little')
        data[body + 0xa0:body + 0xa4] = scales[n % len(scales)].to_bytes(4, 'little')
        row['gp'][1:3] = [index, obj]
        row.update(entry=0xc0700, max_steps=512, name=f'light-function-{n}', expected=int(bool(key)),
                   function=[obj, key, row['gp'][4] - 4], live_x87=[],
                   banks=[dict(address=start, before=bank.hex()) for start, bank in banks.items()])
        del row['stop_before_entries'], row['ordinary']
    return rows


def physical(image, rows, directory):
    original = scalar.original
    initial = original.metadata
    code = original._Code(image, '.text')
    site = 0xc0756
    call = image.read(site, 5)
    if call[0] != 0xe8 or site + 5 + int.from_bytes(call[1:], 'little', signed=True) != 0xbcb70:
        raise ValueError('Unexpected original C0756 instruction')

    def metadata(image):
        result = initial(image)
        for instruction in result['sites']:
            if code.at(instruction['instruction']).mnemonic == 'test':
                for operand in instruction['operands']:
                    if operand['write']:
                        raise ValueError('Unexpected TEST store')
                    operand['read'] = True
        return result
    try:
        original.metadata = metadata
        observed, proof = physical_original(image, rows, directory,
            entries=(0xc0700, 0xbcb70, 0x10de40, 0x10fb70), regions=scalar.BANKS,
            trace_calls=[dict(entry=pc, arguments=3 if pc == 0xbcb70 else 0, gp=True, xmm=True)
                         for pc in (site, 0xbcb70, site + 5)],
            trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    finally:
        original.metadata = initial
    stores, calls = 0, 0
    for row, end in zip(rows, observed['cases'], strict=True):
        if row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']:
            raise ValueError('Incomplete physical call ' + row['name'])
        trace = end['calls']
        if [c['entry'] for c in trace] != [site, 0xbcb70, site + 5] * row['expected']:
            raise ValueError('Missing original BCB70 child ' + row['name'])
        if trace:
            if trace[1]['arguments'] != row['function'] or trace[2]['gp'][4] != row['gp'][4] - 12:
                raise ValueError('Unexpected original BCB70 arguments or stack')
            calls += 1
        stores += len(end['writes'])
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for prior, final in zip(row['banks'], end['banks'], strict=True):
            prior['after'] = final['after']
    proof.update(ordered_stores=stores, genuine_children=calls, no_child=len(rows)-calls)
    return proof


def bindings(scratch, shadow=None):
    source = (ROOT / SHADOW).read_text()
    name = 'c0700'
    if not binding.admitted(source, name):
        raise ValueError('Unrecognized original shadow parent')
    found = binding.body(source, name)
    prepared = shadow.read_text() if shadow else binding.install(source, source, [name])[0]
    parent = binding.body(prepared, name, complete_cfg=True)[0]
    reference = re.search(r'^void native_frame_misc_reference_c0700\(.*?^\}', prepared, re.M | re.S)[0]
    if binding.prefix(name, found) not in parent:
        raise ValueError('Missing bound C0700')
    dispatch = re.search(r'^static void dispatch\(WorldState &s,.*', source, re.M)[0]
    if '0xbcb70u' in dispatch or 's.required(site,target,tail)' not in dispatch:
        raise ValueError('Shadow parent no longer requires BCB70')
    live = (ROOT / scalar.LIVE).read_text()
    output = [re.search(r'^std::uint32_t sign_extend\(.*?^\}', live, re.M | re.S)[0]]
    for child in ('10de40', '10fb70', 'bcb70'):
        text = binding.body(live, child)[0]
        raw = text[text.index('if(s.services.instruction)'):]
        output.append('static void run_' + child + '(WorldState &s) {\n' + raw)
    output += ['namespace original {', found[0], '}', 'namespace bound {', reference, parent, '}']
    (scratch / 'c0700.inc').write_text('\n'.join(output) + '\n')
    # Include the active World callee itself, omitting its unrelated light
    # reconnect and update cases to avoid linking the full game.
    world = (ROOT / WORLD).read_text()
    begin = world.index('    void light_caller_native(')
    end = world.index('    // Returns false in the translated mode:', begin)
    fragment, dropped = re.subn(r'^ *case 0x(?:c4d30|c2cb0)u:.*\n', '', world[begin:end], flags=re.M)
    if dropped != 2 or 'object_function_value(' not in fragment or 'pops=16u;' not in fragment:
        raise ValueError('Changed World native light owner')
    (scratch / 'light_owner.inc').write_text(fragment)
    table = {}
    for path in (scalar.SYMBOLS, scalar.NAMES):
        for address, text in re.findall(r',(0x[0-9a-f]+u),"([^"]+)"\}', (ROOT / path).read_text()):
            if table.setdefault(address, text) != text:
                raise ValueError('Ambiguous compiled symbol')
    (scratch / 'symbol_names.inc').write_text(''.join(f'case {address}: return "{text}";\n'
                                                      for address, text in table.items()))
    return dict(full_alias=bool(shadow), native_sha256=hashlib.sha256(fragment.encode()).hexdigest(),
                parent_sha256=hashlib.sha256(parent.encode()).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--prepared-shadow', type=Path)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--benchmark', action='store_true')
    args = parser.parse_args()
    if scalar.sha(args.xbe) != PIN:
        raise ValueError('Expected the original TU1.5 executable')
    image = scalar.Xbe(args.xbe)
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        report = dict(owners=bindings(scratch, args.prepared_shadow), scratch=str(scratch),
                      retained_large_artifacts=[], sanitizers=args.sanitizers,
                      source_sha256={path: scalar.sha(ROOT / path) for path in SOURCES})
        rows = cases(image)
        report['physical'] = physical(image, rows, scratch)
        fixture = scratch / 'cases.json'
        fixture.write_text(json.dumps(rows))
        binary = scratch / 'check'
        command = [args.compiler, '-std=c++20', '-O2' if args.sanitizers else '-O3',
                   '-fno-fast-math', '-frounding-math', '-ffp-contract=off', '-ffunction-sections',
                   '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-I' + str(ROOT / 'include'),
                   '-I' + str(ROOT / 'src'), '-I' + str(scratch),
                   *(str(ROOT / path) for path in (TEST, *UNITS)), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        subprocess.run(command, timeout=300, check=True)
        report['compiler_command'] = command
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        modes = [('direct', ''), ('ordinary', scalar.REFERENCE), ('reference_parent', 'HALO2_REFERENCE_FUNCTION_SCALE'),
                 ('reference_scalar_store', 'HALO2_REFERENCE_WARM_SCALAR_STORE'),
                 ('reference_fusion', 'HALO2_REFERENCE_DIRECT_WRITE_FUSION'),
                 ('reference_dispatch', 'HALO2_REFERENCE_WRITE_DISPATCH')]
        for mode, flag in modes:
            controls = {flag: '1'} if flag else {}
            result = subprocess.run([binary, fixture, mode], env={**env, scalar.STATS: '1', **controls},
                                    capture_output=True, text=True, timeout=100)
            if result.returncode:
                raise RuntimeError(result.stderr[-4000:])
            actual = json.loads(result.stdout)
            report[mode] = actual
            if mode == 'direct':
                match = re.fullmatch(r'Native light scalar: ((?:[a-z_]+=\d+\s*)+)', result.stderr)
                if not match:
                    raise RuntimeError('Missing light scalar counters: ' + result.stderr)
                counters = {k: int(v) for k, v in re.findall(r'([a-z_]+)=(\d+)', match[1])}
                if (counters['calls'] + counters['faults'] != actual['direct'] or
                        counters['faults'] != actual['direct_faults'] or
                        not all(counters[k] for k in ('active', 'policy', 'arguments', 'writes', 'faults'))):
                    raise RuntimeError('Mismatched light scalar counters: ' + result.stderr)
                report['statistics'] = counters
            elif actual['direct'] or actual['native_vs_original'] != report['direct']['native_vs_original']:
                raise RuntimeError('Reference mode changed transfer eligibility or factory behavior')
            if actual['ordered'] != report['physical']['ordered_stores'] or actual['physical'] != len(rows):
                raise RuntimeError('Incomplete physical comparison')
        if args.benchmark:
            timings = dict(direct=[], ordinary=[])
            for n in range(9):
                for mode in (('direct', 'ordinary') if n % 2 else ('ordinary', 'direct')):
                    result = subprocess.check_output([binary, fixture, 'bench'], text=True,
                                                     env={**env, scalar.REFERENCE: '1' if mode == 'ordinary' else ''})
                    timings[mode].append(json.loads(result)['ns'])
            report['microbenchmark'] = dict(samples=timings, median_ns={k: statistics.median(v) for k, v in timings.items()},
                                            scope='isolated C0700 with real native BCB70 light factory in SourceRuntimeMemory')
        report['passed'] = True
        if args.report:
            args.report.parent.mkdir(parents=True, exist_ok=True)
            args.report.write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps({k: report[k] for k in ('direct', 'ordinary', 'reference_parent', 'statistics')}))


if __name__ == '__main__':
    main()
