#!/usr/bin/env python3
"""Check private 41A31 → C0700 against the original Xbox and the live ABI route."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import statistics
import struct
import subprocess
import sys
import tempfile
from unittest.mock import patch

import validate_native_light_scalar_transfer_tu15 as light
from validate_native_collection_math_tu15 import ROOT, fingerprints, physical_original, sha

TEST = 'tests/native_tu15_frame_attachment_scale_tests.cpp'
MODEL = 'src/rendering/models/source_model_render_tu15_generated.cpp'
STACK, SP = 0x62000000, 0x62000350
PINS = {
    (0x41a26, 0x41a36): 'e714bc523ccc7e432224741fdffa109b7ef2f9c6645ad47c7a507953d57cea67',
    (0xc0700, 0xc0786): 'aaf3636423f03703db82ad1f942af49fb89cd77ef4893d213638502d42c2b97d',
}
OUTER_CONTROLS = ('HALO2_REFERENCE_FRAME_ATTACHMENT_SCALE', 'HALO2_REFERENCE_OBJECT_SCALAR_TRANSFER',
                  'HALO2_REFERENCE_FUNCTION_SCALE', 'HALO2_VERIFY_FUNCTION_SCALE',
                  'HALO2_REFERENCE_NATIVE_FRAME_TICK', 'HALO2_CENSUS_NATIVE_BRIDGES',
                  'HALO2_LIVE_DISPATCH_STATS', 'HALO2_REFERENCE_LIGHT_CALLERS_TU15',
                  'HALO2_LIGHT_CALLERS_DIFFERENTIAL_TU15')
PRIVATE_CONTROLS = ('HALO2_REFERENCE_WRITE_DISPATCH', 'HALO2_REFERENCE_FRAME_ATTACHMENTS',
                    'HALO2_REFERENCE_ATTACHMENT_SCHEDULE', 'HALO2_VERIFY_ATTACHMENT_SCHEDULE',
                    'HALO2_REFERENCE_LIVE_RENDER_DISPATCH')


def check(ok, reason):
    if not ok:
        raise ValueError(reason)


def sources():
    entries = [TEST, MODEL, *light.SOURCES]
    return fingerprints(''.join(f'#include "{ROOT/name}"\n' for name in entries), __file__)


def authenticate(work):
    model = (ROOT/MODEL).read_text()
    check(light.binding.admitted(model, '41970'), 'Unrecognized 41970')
    body = light.binding.body(model, '41970')[0]
    check('selected(0xc0700u,s.image);s.push(0x41a31u,selected(0x41a36u,s.image));'
          'dispatch(s,target,0x41a31u,false);' in body, 'Unexpected 41A31 CALL')
    dispatch = re.search(r'^static void dispatch\(WorldState &s,.*', model, re.M)[0]
    check('0xc0700u' not in dispatch and 's.required(site,target,tail)' in dispatch,
          'Model unit no longer requires C0700')
    world = (ROOT/light.WORLD).read_text()
    check('if(Impl::light_caller_mode()==Impl::LightCallerMode::native) '
          'schedule.bind_scale(impl_->light_caller_stats);' in ' '.join(world.split()),
          'Missing native-mode private scale hook')
    check('c.instruction==0x41a31u && c.target==0xc0700u' in world and
          'light_scale.emplace(effect_frame_owner(),owner,this,valid_frame_transfer,light_caller_stats);' in world,
          'Required Shadow scale boundary changed')
    return dict(**light.bindings(work), caller_sha256=hashlib.sha256(body.encode()).hexdigest(),
                generated={p.name:sha(p) for p in work.glob('*.inc')})


def physical(image, work, report):
    rows = light.cases(image)
    for row in rows:
        # The private 41970 entrance refuses DF. The controls change it
        # after the prior marker service to check admission at the CALL.
        row['eflags'] &= ~0x400
        gp = row['gp']
        gp[3] = struct.unpack('<h', struct.pack('<H', gp[0] & 65535))[0] & 0xffffffff
        gp[4], gp[6], gp[7] = SP, gp[2], gp[1]
        row.update(entry=0x41a31, stop_pc=0x41a36)
        row['function'][2] = SP-8
        page = row['banks'][-1]
        check(page['address'] == STACK, 'Unexpected scale stack')
        page['before'] += '00'*8192
        row['return_pc'], row['matrix'], row['source'] = struct.unpack_from(
            '<3I', bytes.fromhex(page['before']), SP-STACK)

    # Same read-only TEST operand correction as the inner C0756 validator.
    original = light.scalar.original
    initial = original.metadata
    code = original._Code(image, '.text')

    def metadata(image):
        result = initial(image)
        for site in result['sites']:
            if code.at(site['instruction']).mnemonic == 'test':
                for operand in site['operands']:
                    check(not operand['write'], 'Unexpected TEST store')
                    operand['read'] = True
        return result

    with patch.object(original, 'metadata', metadata):
        observed, proof = physical_original(image, rows, work,
            entries=(0x41970, 0xc0700, 0xbcb70, 0x10de40, 0x10fb70),
            regions=(*light.scalar.BANKS[:-1], (STACK, 12288)),
            trace_calls=[dict(entry=pc, arguments=3 if pc == 0xbcb70 else 0, gp=True, xmm=True)
                         for pc in (0xc0700, 0xc0756, 0xbcb70, 0xc075b)],
            trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    proof.update(named=0, ordered_stores=0)
    for row, result in zip(rows, observed['cases'], strict=True):
        check(row['id'] == result['id'] and result['completed'] and result['live_x87_unchanged'],
              'Incomplete original light call')
        calls = result['calls']
        check([x['entry'] for x in calls] == [0xc0700]+[0xc0756, 0xbcb70, 0xc075b]*row['expected'],
              'Missing physical scale child')
        check(calls[0]['gp'] == row['gp'][:4]+[SP-4]+row['gp'][5:], 'Original C0700 entry mismatch')
        if row['expected']:
            check(calls[2]['arguments'] == row['function'] and calls[-1]['gp'][4] == SP-16,
                  'Incorrect original function parameters')
            proof['named'] += 1
        proof['ordered_stores'] += len(result['writes'])
        row.update(final_gp=result['boundary_gp'], final_eflags=result['boundary_eflags'],
                   final_xmm=result['boundary_xmm'], final_fp=result['after_fp'], writes=result['writes'])
        for prior, final in zip(row['banks'], result['banks'], strict=True):
            prior['after'] = final['after']
    report['physical'] = proof
    return rows


def compare(args, work, report, rows):
    binary = work/'scale'
    fixture = work/'rows.json'
    fixture.write_text(json.dumps(rows))
    command = [args.compiler, '-std=c++20', '-O2' if args.sanitizers else '-O3', '-DNDEBUG',
               '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-ffunction-sections',
               '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Isrc', '-Iinclude',
               '-I'+str(work), TEST, *light.UNITS, '-o', str(binary)]
    if args.sanitizers:
        command[1:1] = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    report.update(compile=command, fixture_sha256=sha(fixture), controls={})
    compiled = subprocess.run(command, cwd=ROOT, text=True, capture_output=True, timeout=420)
    check(not compiled.returncode, compiled.stderr[-2200:])
    report.update(host_sha256=sha(binary))
    env = {k:v for k,v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
    physical = report['physical']
    for flag in ('', *OUTER_CONTROLS, *PRIVATE_CONTROLS):
        mode = 'direct' if not flag else 'disabled' if flag in PRIVATE_CONTROLS else 'ordinary'
        key = flag or 'direct'
        switches = {flag:'1'} if flag else {}
        run = subprocess.run([binary, fixture, mode], text=True, capture_output=True, timeout=120,
                             env={**env, **switches, 'HALO2_NATIVE_FRAME_TICK_STATS':'1'})
        check(not run.returncode, key+' failed '+run.stderr[-1600:])
        result = json.loads(run.stdout)
        report['controls'][key] = result
        counter = re.search(r'^Native attachment scale: calls=(\d+) named=(\d+) declined=(\d+) faults=(\d+)$',
                            run.stderr, re.M)
        if not flag:
            check(counter and list(map(int, counter.groups())) ==
                  [result['admitted'], physical['named']+2, result['outer'], result['interrupted']],
                  'Wrong scale counters '+run.stderr[-900:])
            report['counters'] = counter[0]
            check(result['admitted'] == len(rows)+8 and result['interrupted'] == 6,
                  'Missing post-admission error paths')
        else:
            check(not counter and not result.get('admitted'), key+' still used direct scale')
        if mode == 'disabled':
            check(result == {'private_41970':False}, 'Private 41970 entered with '+key)
            continue
        check(result['physical'] == len(rows) == physical['cases'] and
              result['unnamed'] == len(rows)-physical['named'] and
              result['stores'] == physical['ordered_stores'] and result['faults'] == 17,
              key+' incomplete coverage')
        for field in ('cases', 'high_eax', 'retired_stack', 'xmm'):
            check(result[field] == report['controls']['direct'][field], key+' changed '+field)

    if args.benchmark:
        data = json.loads(subprocess.check_output([binary, fixture, 'benchmark'], env=env, timeout=120))
        report['timing'] = {}
        for label, samples in data.items():
            check(len(samples) == 21 and all(min(x)>0 for x in samples), 'Missing CPU pairs')
            savings = [a-b for a,b in samples]
            report['timing'][label] = dict(pairs=samples, ordinary_ns=statistics.median(a for a,b in samples),
                direct_ns=statistics.median(b for a,b in samples), paired_saving_ns=statistics.median(savings),
                faster_pairs=sum(n>0 for n in savings))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--report', type=Path, required=True)
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--sanitizers', action='store_true')
    group.add_argument('--benchmark', action='store_true')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run through tools/run_test.py')
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        report = dict(passed=False, scratch=directory, argv=sys.argv, retained_large_artifacts=[],
            scope='41A31 to 41A36, actual light factory and local required owner. Port comparison includes '
                  'all register, flag, memory, serial, cursor, observer and error results. Report the known '
                  'native BCB70 high EAX, XMM2..4 and retired stack differences from Xbox separately. '
                  'The optional timing uses 21 alternating 8192-call thread CPU pairs per input. '
                  'It excludes the broader World lookup and rendering.')
        try:
            check(sha(args.xbe) == light.PIN, 'Expected Xbox TU1.5 English')
            image = light.scalar.Xbe(args.xbe)
            for (a,b), expected in PINS.items():
                check(hashlib.sha256(image.read(a, b-a)).hexdigest() == expected, 'Wrong original '+hex(a))
            work = Path(directory)
            report.update(xbe_sha256=light.PIN, pins={hex(a):h for (a,_),h in PINS.items()},
                          source_sha256=sources(), bindings=authenticate(work))
            compare(args, work, report, physical(image, work, report))
            check(report['source_sha256'] == sources(), 'Source cohort changed')
            report['passed'] = True
        except Exception as error:
            report['error'] = str(error)
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=1)+'\n')
        print(json.dumps({k:report[k] for k in ('passed', 'counters', 'error') if k in report}))
        return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
