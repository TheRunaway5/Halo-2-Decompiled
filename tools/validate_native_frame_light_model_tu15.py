#!/usr/bin/env python3
"""Compare the 118222 lighting model call to unchanged TU1.5 i386 instructions."""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile
from unittest.mock import patch

import capstone
import oracle_native_campaign_screen_lifecycle_tu15 as common
from research_mp_sandbox_update_functions import Xbe
from validate_native_collection_math_tu15 import ROOT, PIN, SOURCES, fingerprints, physical_original, sha
from validate_native_frame_object_updates_tu15 import matrix_metadata

TEST = 'tests/native_tu15_frame_light_model_physical.cpp'
CALL, RESUME = 0x118222, 0x118227
PINS = {
    (CALL, RESUME): '74878730088b1c92731d8df13d24f0972e159600f16d2841b252e9a4ab3d50a7',
    (0x212c70, 0x212d37): '9f37bd66e75d282d822270b6f20b0f8543d916d507687e0da7ec222e1e9dc719',
    (0xbc190, 0xbc1f7): 'df88335ee9ffef91a59fbb6c982fc023a5d0e5a8ca8b7b36ff0ad1249f903780',
    (0x144bf0, 0x144ca2): '70cf324ebfbc402707aea406b727572e20f05ce229f897701a817af46691878a',
    (0x145560, 0x145671): '3f83cab8ed77025312ffbb1c425a0c5907affa8c5be1f7f771e594601e251686',
}
STACK, DATA = 0x600fe000, 0x61000000
GLOBALS = (0x46a000, 0x4ec000, 0x4f0000)
ROWS, OBJECT, PARENT = DATA+0x80, DATA+0x201, DATA+0x480
TAGS, DEFINITION, MODEL, RENDER = DATA+0x700, DATA+0x930, DATA+0xa08, DATA+0xbf3
MODES = ('direct', 'record', 'no_model', 'no_render', 'alias', 'guard', 'observer', 'after',
         'watched', 'serial', 'split', 'readonly', 'bounds', 'mismatch', 'unaligned', 'wrong_handle')
SPECIAL = (0, 0x80000000, 1, 0x80000001, 0x007fffff, 0x00800000, 0x7f800000, 0xff800000,
           0x7f801234, 0xffc05678, 0x7fc09876, 0xff800321, 0x7f7fffff, 0xff7fffff, 0xbf800000, 0x3f800000)
HEAD = (CALL, 0x212c93, 0x212c97, 0x212ca2, 0x212cb9, 0x212ce1, 0x212ce9, 0x212cf4, 0x212cf5, 0x212cf8,
        0xbc190, 0xbc195, 0xbc1a4, 0xbc1a8, 0xbc1b8, 0x144bf8, 0x144bfc, 0x144bfd, 0x144bfe,
        0x144c06, 0x144c0b, 0x144c11, 0x144c54, 0x144c5c, 0x144c65, 0x144c6f, 0x144c74, 0x144c7a,
        0x144c80, 0x144c84, 0x144c89, 0x144c90, 0x144c96, 0x144c9d)
PARENT_SITES = (0xbc1e6, 0xbc1e9, 0x1455cd, 0x1455d2, 0x145600, 0x145605,
                0x145633, 0x145638, 0x145661, 0x145666, 0x14566a)
TAIL = (0x212d08, 0x212d0e, 0x212d12, 0x212d16, 0x212d19, 0x212d1c)
STRIDE = 11*4+5*180+8192+51*28


def digest(data):
    return hashlib.sha256(data).hexdigest()


def sources():
    files = fingerprints(f'#include "{Path(TEST).name}"\n', __file__)
    for name in ('observe_native_campaign_ai_vector_math_tu15.cpp', 'oracle_native_campaign_screen_lifecycle_tu15.py',
                 'research_mp_sandbox_update_functions.py', 'validate_native_frame_object_updates_tu15.py',
                 'generate_physics_live_support_tu15.py'):
        files['tools/'+name] = sha(ROOT/'tools'/name)
    return files


def cases(image, count):
    fixed = [bytearray(4096) for _ in GLOBALS]
    if image.read(0x46a0d0, 4) != struct.pack('<f', 1.0):
        raise ValueError('Physical global scale differs')
    struct.pack_into('<I', fixed[0], 0xd0, 0x3f800000)
    struct.pack_into('<I', fixed[1], 0xbd0, DATA)
    struct.pack_into('<I', fixed[2], 0x414, TAGS)
    rows = []
    packet = bytearray(b''.join(fixed))
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    decoder.detail = True

    def add(sample, parented, mode, stop=0, alias=0):
        rng = random.Random(0x11822200 + 2*sample + parented)
        stack, data = (bytearray(rng.randbytes(4096)) for _ in range(2))
        sp = STACK + 0x700 + (sample % 8) * 4 + int(mode == 'unaligned')
        view = sp + 16
        # Alias 1 overlaps the object header and saves. Alias 5 lets
        # 212C97 replace object+B4, which 212CF5 will publish in the view.
        obj = {1:sp-8, 5:sp-0xc4}.get(alias, OBJECT + sample % 4)
        # Definition +38 is reloaded after the matrix. The subsequent model
        # handle store can in turn replace the render handle before 212D0B.
        definition = view + 8 - 0x38 if alias == 2 else DEFINITION
        model = view + 0x3c - 0x24 if alias == 3 else MODEL
        render = RENDER + 17 * (sample % 16)
        handle = ((rng.randrange(0x10000) << 16) | 3)
        index = (-128, -7, -1, 0, 1, 3, 7, 127)[sample % 8]
        # Left operand overlaps the basis in 4, the prior child saves in 6.
        node = {4:view+8, 6:sp-60}.get(alias, DATA + (0x160 if sample & 4 else 0xc20) + sample % 4)
        parent = sp-0x400 if alias in (4, 6) else PARENT

        def put(at, value, form='I'):
            base, bank = (STACK, stack) if at < DATA else (DATA, data)
            struct.pack_into('<'+form, bank, at-base, value)

        def number(i):
            if sample % 4 == 1:
                return SPECIAL[(sample+i) % len(SPECIAL)]
            if sample % 4 == 2:
                return rng.getrandbits(32)
            if sample % 4 == 3:
                return rng.choice(SPECIAL[8:12])
            return struct.unpack('<I', struct.pack('<f', rng.randrange(-512, 513)/32))[0]

        put(DATA+0x44, ROWS)
        put(ROWS+3*12+8, obj)
        put(ROWS+7*12+8, parent)
        for tag, address in ((5, definition), (9, model), (13, render)):
            put(TAGS+16*tag+8, address)
        put(obj, 0xa1240005)
        put(definition+0x38, 0xffffffff if mode == 'no_model' else 0xb2090009)
        put(model+0x24, 0xffffffff if mode == 'no_render' else 0xaa88000d)
        put(obj+0x14, 0x51670007 if parented else 0xffffffff)
        put(obj+0x18, index, 'b')
        put(obj+0xb4, rng.getrandbits(32))
        offsets = (-32768, -1, 0, 32767)
        put(obj+0x116, offsets[sample % 4], 'h')
        put(obj+0x11a, offsets[(sample+2) % 4], 'h')
        for i in range(9):
            put(obj+0x64+4*i, number(i))
        scale = SPECIAL[(sample+15) % 16]
        if sample >= 16 and sample % 4 == 0:
            scale = (0x3f800000, 0xbf400000, 0x40000000, 0x3e800000)[sample//4 % 4]
        if parented:
            put(parent+0x116, node-parent-52*index, 'h')
            for i in range(13):
                put(node+4*i, number(i+9) if i else scale)

        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[0], gp[4], gp[5], gp[6] = handle, sp+4, obj+int(mode == 'mismatch'), view
        flags = 0x202 | (rng.getrandbits(12) & 0x8d5)
        xmm = [[rng.getrandbits(32) for _ in range(4)] for _ in range(8)]
        denormals = (0, 0x8040, 0x40, 0x8000)[(sample//16) % 4]
        fp = [(0x7f, 0x27f, 0x37f)[sample % 3] | ((sample % 4) << 10),
              0x4100 | ((sample % 8) << 11) | (sample & 63),
              0x1f80 | (((sample//4) % 4) << 13) | denormals | (sample & 63)]
        st = ['0000000000000080ff3f'] if sample & 1 else []
        end = stop or RESUME
        if mode == 'after':
            op = next(decoder.disasm(image.read(stop, 15), stop))
            end = op.operands[0].imm if op.mnemonic == 'call' else stop+op.size
        head = struct.unpack_from('<3I', stack, sp+4-STACK)
        banks = [dict(address=address, before=raw.hex()) for address, raw in
                 zip((STACK, DATA, *GLOBALS), (stack, data, *fixed))]
        rows.append(dict(id=len(rows), name=f'{sample}-{int(parented)}-{mode}-{stop:x}-{alias}',
                         entry=CALL, stop_pc=end, stop=stop, mode=mode, parented=parented,
                         sample=sample, gp=gp, eflags=flags, before_fp=fp, live_x87=st, xmm=xmm,
                         return_pc=head[0], matrix=head[1], source=head[2], banks=banks, max_steps=512,
                         strict_writes=True, scale=scale, alias=alias))
        packet.extend(struct.pack('<47I', MODES.index(mode), stop, *gp, flags, *fp, len(st), *sum(xmm, [])))
        packet.extend(stack)
        packet.extend(data)

    for sample in range(count):
        for attached in (False, True):
            add(sample, attached, 'direct')
            add(sample, attached, 'record')
    for mode in ('no_model', 'no_render', 'watched', 'serial', 'split', 'bounds', 'mismatch', 'unaligned', 'wrong_handle'):
        add(1, True, mode)
    for alias in range(1, 7):
        add(1, alias in (4, 6), 'alias', alias=alias)
    add(1, True, 'readonly', 0x212d19)
    for pc in HEAD[1:] + PARENT_SITES + TAIL:
        for mode in ('guard', 'observer', 'after'):
            add(1, True, mode, pc)
    return rows, packet


def compile_host(args, work):
    binary = work/'light_model'
    command = [args.compiler, '-std=c++20', '-O2', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
               '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-ffunction-sections',
               '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Isrc', '-Iinclude',
               TEST, *SOURCES, '-o', str(binary)]
    if args.sanitizers:
        command[1:1] = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    if args.trace_direct:
        command[1:1] = ['-DHALO2_LIGHT_MODEL_TRACE_DIRECT', '-fno-builtin-memmove', '-Wl,--wrap=memmove']
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, timeout=300)
    if result.returncode:
        raise ValueError(result.stderr[-2600:])
    return binary, command


def run_host(binary, packet, rows):
    env = {k:v for k,v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
    host = subprocess.run([binary], input=packet, capture_output=True, env=env, timeout=90)
    if host.returncode or len(host.stdout) != STRIDE*len(rows):
        index = len(host.stdout)//STRIDE
        case = rows[index]['name'] if index < len(rows) else 'end'
        raise ValueError(f"{case} host stopped: {host.stderr.decode()[-1200:]}")
    return host.stdout


def physical(image, rows, work):
    # Pin and correct the existing four MOVHPS stores in 145560. The bytes
    # of the physical executable, its calls and operands are never modified.
    with patch.object(common, 'metadata', matrix_metadata):
        return physical_original(image, rows, work, entries=(0x1181f0,0x212c70,0xbc190,0x144bf0,0x145560),
                                 regions=tuple((base,4096) for base in (STACK,DATA,*GLOBALS)),
                                 trace_calls=[dict(entry=at,arguments=n,gp=True,xmm=True) for at,n in
                                              ((0x212c70,0),(0xbc190,1),(0x144bf0,0),(0x145560,1))],
                                 trace_extended=True, capture_boundary_x87=True)


def compare(row, original, stream, full, totals, trace_direct):
    name, mode, stop = row['name'], row['mode'], row['stop']
    offset = row['id'] * STRIDE
    result, pc, serial, count, entries, attempted, width, seen, direct, parented, stores = struct.unpack_from(
        '<11I', stream, offset)
    if not original['completed'] or original['id'] != row['id'] or not original['live_x87_unchanged']:
        raise ValueError(f'{name} physical original failed to reach its boundary')
    if original['boundary_x87'] != row['live_x87']:
        raise ValueError(f'{name} changed original x87 contents')

    def registers(at, gp, flags, fp, xmm, x87, intermediate=False):
        wanted = gp + [flags] + fp + [len(x87)] + sum(xmm, [])
        actual = struct.unpack_from('<45I', stream, at)
        # The checked ModelView port retains its locals until the next
        # child or return. At an interrupted access it has no published GP
        # or EFLAGS result. All completed calls and entries compare them.
        for index in range(9 if intermediate else 0, 45):
            if wanted[index] != actual[index]:
                raise ValueError(f'{name} register[{index}] original={wanted[index]:08x} native={actual[index]:08x}')

    registers(offset+44, original['boundary_gp'], original['boundary_eflags'], original['after_fp'],
              original['boundary_xmm'], original['boundary_x87'], bool(stop))
    wanted_pc = stop or {'no_model': 0x212d36, 'no_render': 0x212d2e}.get(mode, 0x212d25)
    if pc != wanted_pc:
        raise ValueError(f'{name} cursor {pc:x} differs from {wanted_pc:x}')
    expected = {'direct':0, 'record':3, 'guard':2, 'observer':2, 'after':2, 'watched':2, 'serial':2}.get(mode, 1)
    if result != expected:
        raise ValueError(f'{name} unexpected direct result {result} expected {expected}')
    calls = list(original['calls'])
    # The observer stops before recording an entry at the stop address.
    # BC190 pushes immediately, so a refused first push still has a child
    # entry. Verify its physical stop state against the uninterrupted call.
    if stop == 0xbc190 and mode in ('guard', 'observer'):
        entry = full['calls'][1]
        for key, state in (('gp', 'boundary_gp'), ('eflags', 'boundary_eflags'), ('xmm', 'boundary_xmm'),
                           ('fp', 'after_fp'), ('live_x87', 'boundary_x87')):
            if entry[key] != original[state]:
                raise ValueError(f'{name} original stopped BC190 differs at {key}')
        calls.append(entry)
    expected_calls = [0x212c70]
    if mode not in ('no_model', 'no_render'):
        expected_calls += [0xbc190, 0x144bf0]
        if row['parented']:
            expected_calls.append(0x145560)
    if stop:
        prior = (HEAD+PARENT_SITES+TAIL)[:(HEAD+PARENT_SITES+TAIL).index(stop)]
        expected_calls = [child for child, site in zip(expected_calls, (CALL, 0x212cf8, 0xbc1b8, 0xbc1e9))
                          if site in prior]
    if [c['entry'] for c in calls] != expected_calls or entries != (1 if direct else len(calls)):
        raise ValueError(f'{name} changed checked call order')
    matrix = row['gp'][4] + 20
    for i, child in enumerate(calls):
        args = [matrix] if child['entry'] in (0xbc190, 0x145560) else []
        if child['arguments'] != args:
            raise ValueError(f'{name} unexpected child argument at {child["entry"]:x}')
        if i < entries:
            registers(offset+44+180*(i+1), child['gp'], child['eflags'], child['fp'], child['xmm'], child['live_x87'])
    totals['entries_checked'] += entries

    previous = {b['address']: bytearray.fromhex(b['before']) for b in row['banks']}
    after = {b['address']: bytes.fromhex(b['after']) for b in original['banks']}
    events = []
    for w in original['writes']:
        address = w['address']
        base, index = address & ~4095, address & 4095
        old, new = (bytes.fromhex(w[k]) for k in ('before', 'written'))
        if base != STACK or old != previous[base][index:index+len(old)] or len(new) not in (4, 8):
            raise ValueError(f'{name} bad physical write at {address:x}')
        previous[base][index:index+len(new)] = new
        events.append(struct.pack('<III8s8s', w['instruction'], address, len(new), old, new))
    if previous != after:
        raise ValueError(f'{name} physical writes do not account for every changed byte')
    data = offset + 44 + 5*180
    expected_bytes = after[STACK]+after[DATA]
    actual = stream[data:data+8192]
    if actual != expected_bytes:
        pos = next(i for i, pair in enumerate(zip(expected_bytes, actual)) if pair[0] != pair[1])
        raise ValueError(f'{name} changed byte {(STACK if pos<4096 else DATA)+(pos&4095):x}')
    sequence = HEAD + (PARENT_SITES if row['parented'] else ()) + TAIL
    if mode in ('no_model', 'no_render'):
        sequence = HEAD[:4 if mode == 'no_model' else 5]
    if stop:
        n = sequence.index(stop) + int(mode == 'after')
        if original['writes'] != full['writes'][:n]:
            raise ValueError(f'{name} changed interrupted original prefix')
        sequence = sequence[:n]
    if tuple(w['instruction'] for w in original['writes']) != sequence:
        raise ValueError(f'{name} missing physical stores')
    if serial != len(events)+int(mode == 'observer'):
        raise ValueError(f'{name} serial {serial} differs from {len(events)} stores')
    if mode in ('guard', 'observer'):
        w = full['writes'][len(events)]
        if (stop, attempted, width, seen) != (w['instruction'], w['address'], len(bytes.fromhex(w['written'])), len(events)):
            raise ValueError(f'{name} wrong blocked store or callback order')
    elif seen != (len(events)-1 if mode == 'after' else 0) or attempted or width:
        raise ValueError(f'{name} unowned callbacks')
    records = stream[data+8192:data+8192+28*count]
    if direct:
        if mode != 'direct' or (direct, parented, stores, count) != (
                1, int(row['parented']), len(events)-1, len(events)-1 if trace_direct else 0):
            raise ValueError(f'{name} direct tally changed')
        if trace_direct:
            # Direct writes carry no instruction tag. Their exact destination,
            # width and before/after bytes must follow the physical sequence.
            for i, event in enumerate(events[1:]):
                if records[28*i:28*(i+1)] != bytes(4)+event[4:]:
                    raise ValueError(f'{name} direct store differs at {sequence[i+1]:x}')
            totals['traced_direct_stores'] += count
        totals['direct_stores'] += stores
        totals['direct_parented' if parented else 'direct_plain'] += 1
    else:
        if count != len(events) or records != b''.join(events) or parented or stores:
            raise ValueError(f'{name} callback trace differs from original ordered stores')
        totals['observed_stores'] += count
    totals['physical_stores'] += len(events)
    totals['cases'] += 1
    totals['interrupted'] += int(bool(stop))


def validate(args, work, report):
    if sha(args.xbe) != PIN:
        raise ValueError('Expected English Xbox TU1.5')
    image = Xbe(args.xbe)
    for (start, end), expected in PINS.items():
        if digest(image.read(start, end-start)) != expected:
            raise ValueError(f'Original TU1.5 changed at {start:x}')
    rows, packet = cases(image, args.count)
    report.update(source_sha256=sources(), xbe_sha256=PIN, pins={hex(a):p for (a,b),p in PINS.items()},
                  fixture_sha256=digest(packet), modes=dict(Counter(r['mode'] for r in rows)))
    binary, report['compile'] = compile_host(args, work)
    output = run_host(binary, packet, rows)
    report.update(host_sha256=sha(binary), results_sha256=digest(output))
    observed, report['physical'] = physical(image, rows, work)
    originals = observed['cases']
    full = next(o for r,o in zip(rows, originals, strict=True)
                if r['mode']=='direct' and r['parented'] and r['sample']==1)
    totals = Counter()
    differences = []
    for row, original in zip(rows, originals, strict=True):
        try:
            compare(row, original, output, full, totals, args.trace_direct)
        except ValueError as error:
            differences.append(str(error))
    report['totals'] = dict(totals)
    if differences:
        report['differences'] = differences[:32]
        raise ValueError(f'{len(differences)} light model mismatches. First was {differences[0]}')
    for key, value in {'direct_plain':args.count, 'direct_parented':args.count,
                       'direct_stores':89*args.count, 'traced_direct_stores':89*args.count if args.trace_direct else 0,
                       'interrupted':151}.items():
        if totals[key] != value:
            raise ValueError(f'Missing {key} coverage')
    report['coverage'] = dict(
        mxcsr_rounding=sorted({r['before_fp'][2] >> 13 & 3 for r in rows}),
        mxcsr_daz_ftz=sorted({hex(r['before_fp'][2] & 0x8040) for r in rows}),
        x87_rounding=sorted({r['before_fp'][0] >> 10 & 3 for r in rows}),
        aliases=sorted({r['alias'] for r in rows if r['mode']=='alias'}),
        parent_scales=sorted({hex(r['scale']) for r in rows if r['parented'] and r['mode']=='direct'}),
        store_sites=[hex(pc) for pc in HEAD+PARENT_SITES+TAIL],
        store_trace_sha256=digest(json.dumps([o['writes'] for o in originals], sort_keys=True).encode()),
        call_trace_sha256=digest(json.dumps([o['calls'] for o in originals], sort_keys=True).encode()))
    if (len(report['coverage']['mxcsr_rounding']) != 4 or len(report['coverage']['x87_rounding']) != 4 or
            len(report['coverage']['mxcsr_daz_ftz']) != min(4, args.count//16) or
            not set(map(hex, SPECIAL)) <= set(report['coverage']['parent_scales']) or
            sources() != report['source_sha256']):
        raise ValueError('Rounding coverage or source identities changed')
    report['passed'] = True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--count', type=int, default=64)
    controls = parser.add_mutually_exclusive_group()
    controls.add_argument('--sanitizers', action='store_true')
    controls.add_argument('--trace-direct', action='store_true',
                          help='Also check every direct store via a separate memmove linker control')
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run through tools/run_test.py')
    if not 16 <= args.count <= 192 or args.count % 16:
        parser.error('Choose a multiple of 16 from 16 to 192')
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as name:
        report = dict(passed=False, scratch=name, argv=sys.argv, sanitizers=args.sanitizers,
                      trace_direct=args.trace_direct, retained_large_artifacts=[],
                      scope='Physical CALL through return before TEST AL. Deliver starts after the CALL store. '
                            'Direct mode checks final banks, serial and registers. The trace-direct linker '
                            'control also checks each inner direct write by address, width and before/after bytes. '
                            'The separate checked replay '
                            'checks every store callback and child entry. Interrupted access checks the prefix, '
                            'cursor, FP, XMM and callbacks. The checked parent publishes GP and flags only at '
                            'child entry and successful return.')
        try:
            validate(args, Path(name), report)
        except Exception as error:
            report['error'] = str(error)
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2)+'\n')
        print(json.dumps({k:report[k] for k in ('passed','totals','error') if k in report}))
        return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
