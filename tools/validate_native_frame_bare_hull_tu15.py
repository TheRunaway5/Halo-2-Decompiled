#!/usr/bin/env python3
"""Compare bare-hull pair stages and interrupted feature calls to TU1.5 i386 instructions."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess
import tempfile
import capstone

from validate_native_collection_math_tu15 import ROOT, PIN, SOURCES, fingerprints, physical_original, sha
from research_mp_sandbox_update_functions import Xbe

TEST = 'tests/native_tu15_frame_bare_hull_transfer_tests.cpp'
FEATURES = ('src/physics/native_tu15_contact_features.cpp', 'src/physics/native_tu15_contact_features_handoff.cpp')
# Caller, callee, virtual methods, original jump table and complete vtables.
PINS = {
    (0x2f8968, 0x2f8994): '719c1f91f3e2ea573d8934129af0ff5041c365fb052aa101b4d5bf53e0269198',
    (0x30e930, 0x30e9fd): '36027c7477cb235b992140245f137207f123c90a0d5820fab969beda1be48bdb',
    (0x30ee84, 0x30eeb1): '2748bde7fdc6da530aa3b48e909f0af557b2ac987fcd8e194f2e2e0ce8da9ad5',
    (0x30f458, 0x30f491): 'b6cb252553f5e637009be5ae91ec2b424ada86a6d0f22987796fd8b5c1911bd3',
    (0x3077f0, 0x307986): 'c826ebe151df5cc519f5f6549c6ecceb992a5a2347e10a829124584b4b91740b',
    (0x307988, 0x3079b3): '533c8371259f8be444d6389dbff53386b5540d58f162e0c9c89c8d26f3739650',
    (0x3079c0, 0x307b4e): '4e41ed79e15e8ce61292b8b3e0e9978d856bb4372c0e63f8ec935c2daf94fa07',
    (0x2e8d40, 0x2e8d70): '38a13b9967334e5079fd9e6a02b379676940a85c9960536b1eb7f645bc97d5eb',
    (0x461fe0, 0x462020): 'eda653092c5ef24c9e07075f32a296e6d7cf9965838dd3c3fce42554bb356075',
    (0x4613a0, 0x4613e0): 'f2aa54aaf68fdbf4f28ba47fb3e71fc057dd2a334f1f7f39f20d6dff2c5b68c3',
}
STACK, SHAPE, TABLES = 0x600fe000, 0x61000000, 0x461000
HULL, SPHERE, POINTS = SHAPE, SHAPE + 0x80, SHAPE + 0x100
TOP = STACK + 0x800
LOCAL, BP, CACHE, MATRIX, WORK = TOP - 0xa0, TOP - 0x1c, TOP + 0x14, TOP + 0x20, TOP + 0xf0
AXIS = WORK + 0x120
SPECIAL = (0, 0x80000000, 1, 0x80000001, 0x3f800000, 0x007fffff, 0x00800000, 0x7f800000,
           0xff800000, 0x7f800123, 0xffc05678, 0x7f7fffff)
STAGES = {0x2f8968: 0x30ea00, 0x30e930: 0x30ea00, 0x30ee84: 0x30eeb1, 0x30f458: 0x30f491}
CONTROLS = ('direct', 'alias', 'record', 'trace', 'guard', 'observer', 'after', 'missing', 'readonly',
            'bounds', 'point')
STRIDE = 188 + 8192 + 12 + 36*44


def digest(data):
    return hashlib.sha256(data).hexdigest()


def sources():
    files = fingerprints(''.join(f'#include "{p.split("/",1)[1]}"\n' for p in (TEST, *FEATURES)), __file__)
    for path in ('tools/observe_native_campaign_ai_vector_math_tu15.cpp',
                 'tools/oracle_native_campaign_screen_lifecycle_tu15.py',
                 'tools/research_mp_sandbox_update_functions.py'):
        files[path] = sha(ROOT/path)
    return files


def cases(image, count):
    tables = image.read(TABLES, 8192)
    payload = bytearray(tables + image.read(0x307988, 43))
    rows = []
    for sample in range(count):
        for entry, stop in STAGES.items():
            rng = random.Random(0x3077f0 + sample)
            stack = bytearray(rng.randbytes(4096))
            data = bytearray(rng.randbytes(4096))

            def put(at, *values):
                struct.pack_into(f'<{len(values)}I', stack, at - STACK, *values)

            def number():
                if sample % 4 == 2:
                    return rng.choice(SPECIAL)
                if sample % 4 == 3:
                    return rng.getrandbits(32)
                return struct.unpack('<I', struct.pack('<f', rng.randrange(-512, 513)/32))[0]

            groups = 2 if sample < 16 else 1 + sample % 32
            feature = rng.randrange(4 * groups)
            active = 1 + sample % 3
            struct.pack_into('<I', data, HULL - SHAPE, 0x461fe0)
            struct.pack_into('<I', data, SPHERE - SHAPE, 0x4613a0)
            struct.pack_into('<II', data, HULL + 0x30 - SHAPE, POINTS, groups)
            put(CACHE, feature, 0xffffffff, 0x01040101)
            put(MATRIX, *(number() for _ in range(16)))
            put(WORK, active, 1)
            put(WORK + 16, 0)
            put(LOCAL + 0x4c, 0)
            put(AXIS, *(number() for _ in range(4)))
            if sample < 16:
                # Establish a best value of zero. Each second-row lane that
                # beats it spells one bit of the original improvement mask.
                put(AXIS, 0x3f800000, 0, 0, 0)
                data[0x100:0x160] = bytes(96)
                struct.pack_into('<4f', data, 0x130, *(1 if sample & (1 << n) else -1 for n in range(4)))
            else:
                for i in range(12*groups):
                    struct.pack_into('<I', data, 0x100 + 4*i, number())

            gp = [rng.getrandbits(32) for _ in range(8)]
            if entry == 0x2f8968:
                gp[0], gp[3], gp[4] = SPHERE, HULL, TOP
            else:
                put(BP + 4, 0x2f8994, HULL, SPHERE, MATRIX, CACHE, TOP + 0xe0)
                if entry == 0x30e930:
                    gp[0:5] = [SPHERE, WORK, CACHE, HULL, BP + 4]
                else:
                    gp[3:8] = [AXIS, LOCAL, BP, WORK, WORK + 4]
            xmm = [[rng.getrandbits(32) for _ in range(4)] for _ in range(8)]
            flags = 0x202 | (rng.getrandbits(12) & 0x8d5)
            fp = [(0x7f, 0x27f, 0x37f)[sample % 3] | ((sample % 4) << 10),
                  0x4100 | ((sample & 1) << 9) | (sample & 63),
                  0x1f80 | (((sample // 4) % 4) << 13) | (0x8040 if sample & 16 else 0) | (sample & 63)]
            # Keep the actual three words where the observer seeds a call.
            head = struct.unpack_from('<3I', stack, gp[4] - STACK)
            rows.append(dict(id=len(rows), name=f'{entry:x}-{sample}', entry=entry, stop_pc=stop, gp=gp,
                             eflags=flags, before_fp=fp, live_x87=[], xmm=xmm, max_steps=5000,
                             return_pc=head[0], matrix=head[1], source=head[2], group_count=groups,
                             active=active, feature=feature,
                             banks=[dict(address=p, before=b.hex()) for p, b in (
                                 (STACK, stack), (SHAPE, data), (TABLES, tables))]))
    direct = list(rows)

    def add(source, mode, stop=0, gap=0, next_pc=None):
        row = dict(source, id=len(rows), name=f"{source['name']}-{mode}-{stop:x}", mode=mode,
                   stop=stop, gap=gap, stop_pc=next_pc or stop or source['stop_pc'])
        rows.append(row)
        return row

    for row in direct:
        if row['entry'] == 0x30e930:
            add(row, 'record')
    first = direct[1]
    add(first, 'trace')
    # Lane 3's Z is the private EDI save made by 3079D7. This must
    # consume the new word even when there is no observer or guard.
    alias = add(first, 'alias')
    alias['banks'] = [dict(b) for b in first['banks']]
    stack, shape = (bytearray.fromhex(b['before']) for b in alias['banks'][:2])
    struct.pack_into('<I', shape, 0x30, LOCAL - 80)
    struct.pack_into('<I', stack, CACHE - STACK, 3)
    struct.pack_into('<I', stack, LOCAL - 36 - STACK, 0xdeadbeef)
    alias['banks'][0]['before'] = stack.hex()
    alias['banks'][1]['before'] = shape.hex()

    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for start, end in ((0x3079c0, 0x3079e2), (0x307af7, 0x307b4e), (0x2e8d40, 0x2e8d70)):
        for instruction in decoder.disasm(image.read(start, end-start), start):
            pc = instruction.address
            add(first, 'trace', pc)
            if pc in PRIVATE or pc in (0x307b1b, 0x307b22, 0x307b29, 0x307b36, 0x2e8d63):
                add(first, 'guard', pc)
                add(first, 'observer', pc)
                add(first, 'after', pc, next_pc=pc+instruction.size)
            # Use the first write to each distinct private stack word.
            if pc in PRIVATE and instruction.mnemonic == 'push' and pc != 0x2e8d40:
                for mode in ('missing', 'readonly', 'bounds'):
                    add(first, mode, pc, LOCAL + PRIVATE[pc][0])
    ix = first['feature']
    base = POINTS + 48*(ix//4) + 4*(ix%4)
    for pc, addr in ((0x307b00, CACHE), (0x307b03, HULL+0x30), (0x307b18, base),
                     (0x307b1e, base+16), (0x307b25, base+32)):
        add(first, 'point', pc, addr)
    for row in rows:
        payload += struct.pack('<48I', row['entry'], CONTROLS.index(row.get('mode', 'direct')),
                               row.get('stop', 0), row.get('gap', 0), *row['gp'], row['eflags'],
                               *row['before_fp'], *sum(row['xmm'], []))
        for bank in row['banks'][:2]:
            payload += bytes.fromhex(bank['before'])
    return rows, payload

# Every one of these stores must be present, including duplicate writes
# and counter updates that do not survive to the return boundary.
PRIVATE = {
    0x3079c0: (-20, HULL), 0x3079c1: (-24, CACHE), 0x3079c6: (-28, BP),
    0x3079cb: (-32, WORK), 0x3079d7: (-36, WORK + 4), 0x3079d8: (-20, HULL),
    0x307afc: (-4, 1), 0x307b40: (-4, 0),
    0x2e8d40: (-20, BP), 0x2e8d4d: (-44, WORK), 0x2e8d4e: (-48, WORK + 4),
}
# Intel Vol. 2B, SAL/SAR/SHL/SHR, Flags Affected. AF is undefined
# after a nonzero shift. Only these interrupted PCs retain such an AF.
# Require the port's AF=0 and still compare every other bit, including OF.
SHIFT = {
    0x307b0b: 0x307b08, 0x307b0e: 0x307b08, 0x307b11: 0x307b0e,
    **{pc: 0x2e8d5d for pc in (0x2e8d60,0x2e8d63,0x2e8d66,0x2e8d68,0x2e8d69,0x2e8d6a,0x2e8d6c,0x2e8d6d)}
}


def check_calls(row, source):
    calls = source['calls']
    entry = row['entry']
    if entry in (0x2f8968, 0x30e930):
        expected = [(0x30e930, WORK, BP + 4, [HULL, SPHERE, MATRIX, CACHE, TOP + 0xe0]),
                    (0x3079c0, HULL, LOCAL - 16, [CACHE, 1, WORK + 0x20]),
                    (0x2e8d40, SPHERE, LOCAL - 16, [CACHE + 2, 1, WORK + 0xe0])]
    else:
        dest = WORK + 0x20 + row['active']*16
        expected = [(0x3077f0, HULL, LOCAL - 12, [AXIS, dest]),
                    (0x307983, source['boundary_gp'][1], LOCAL - 12, [])]
        # The RET 8 changes only ESP. Check the original EAX/ECX/EDX
        # result and every XMM register again at the return instruction.
        last = calls[-1]
        gp = list(last['gp'])
        gp[4] += 12
        if (gp != source['boundary_gp'] or last['eflags'] != source['boundary_eflags']
                or last['xmm'] != source['boundary_xmm'] or last['fp'] != source['after_fp']):
            raise ValueError('Unexpected original 307983 return')
    actual = [(v['entry'], v['gp'][1], v['gp'][4], v['arguments']) for v in calls]
    if actual != expected:
        raise ValueError(f"{row['name']} wrong original virtual dispatch {actual}")


def compare(row, source, output, stats, full, flags):
    name, entry = row['name'], row['entry']
    mode, stop = row.get('mode', 'direct'), row.get('stop')
    init = entry in (0x2f8968, 0x30e930)
    if (not source['completed'] or row['id'] != source['id'] or not source['live_x87_unchanged']
            or source['boundary_x87']):
        raise ValueError(f'Original did not reach {name} continuation')
    if not stop:
        check_calls(row, source)
    offset = row['id'] * STRIDE
    values = struct.unpack_from('<47I', output, offset)
    cursor, serial, depth = values[:3]
    if depth or cursor != (stop or (0x30e9fb if init else 0x307983)):
        raise ValueError(f'Wrong continuation in {name}')
    for key, actual in (('boundary_gp', list(values[3:11])), ('boundary_eflags', values[11]),
                        ('after_fp', list(values[12:15])),
                        ('boundary_xmm', [list(values[i:i+4]) for i in range(15,47,4)])):
        expected = source[key]
        if key == 'boundary_eflags' and stop in SHIFT:
            flags.append(dict(case=name, shift_pc=hex(SHIFT[stop]), native=hex(actual), original=hex(expected)))
            expected &= ~0x10
        if actual != expected:
            raise ValueError(f'{name} {key} native={actual} original={source[key]}')
    before = {b['address']: bytes.fromhex(b['before']) for b in row['banks']}
    after = {b['address']: bytes.fromhex(b['after']) for b in source['banks']}
    frame = output[offset+188:offset+188+4096]
    shape = output[offset+188+4096:offset+188+8192]
    if shape != after[SHAPE] or shape != before[SHAPE] or after[TABLES] != before[TABLES]:
        raise ValueError(f'{name} shape or table changed')
    saved = bytearray(before[STACK])
    private = []
    stores = []
    for w in source['writes']:
        pc, at = w['instruction'], w['address'] - STACK
        data = bytes.fromhex(w['written'])
        if not 0 <= at <= 4096 - len(data) or saved[at:at+len(data)] != bytes.fromhex(w['before']):
            raise ValueError(f'{name} invalid original store at {pc:x}')
        saved[at:at+len(data)] = data
        if init and pc in PRIVATE:
            relative, value = PRIVATE[pc]
            if at != LOCAL - STACK + relative or data != struct.pack('<I', value):
                raise ValueError(f'{name} changed private save at {pc:x}')
            private.append(pc)
        # The frame owner publishes each MOVAPS in two 8-byte writes.
        # The sphere feature's raw zero vector remains a single store.
        width = 8 if pc in (0x30e9e9, 0x307892) else len(data)
        for n in range(0,len(data),width):
            stores.append(struct.pack('<III16s16s',pc,w['address']+n,width,
                                      bytes.fromhex(w['before'])[n:n+width],data[n:n+width]))
    expected_saves = list(PRIVATE) if init else []
    if stop:
        expected_saves = expected_saves[:len(private)]
    if after[STACK] != saved or private != expected_saves:
        raise ValueError(f'{name} original stack accounting changed')
    if stop and source['writes'] != full['writes'][:len(source['writes'])]:
        raise ValueError(f'{name} original store prefix changed')
    if mode == 'alias' and struct.unpack_from('<I',saved,WORK + 0x28 - STACK)[0] != WORK+4:
        raise ValueError('Aliased Z did not consume the private EDI save')
    different = {i + STACK - LOCAL for i in range(0,4096,4) if saved[i:i+4] != frame[i:i+4]}
    if frame != saved:
        raise ValueError(f'{name} stack differs at {sorted(different)}')
    stats['complete_stack_matches'] += 1
    # A registry observer sees a write admitted by the guard, before
    # memory publication. Its rejected write therefore counts in the
    # port serial while the original stack still holds the old bytes.
    admitted = len(stores) + int(mode == 'observer')
    if serial != admitted:
        raise ValueError(f'{name} native write serial {serial} expected {admitted}')
    pos = offset+188+8192
    count, at, width = struct.unpack_from('<III',output,pos)
    if mode in ('guard','observer'):
        next_store = full['writes'][len(source['writes'])]
        if (stop,at,width) != (next_store['instruction'],next_store['address'],len(next_store['written'])//2):
            raise ValueError(f'{name} incorrect interrupted store')
    if mode in ('record','after'):
        if count != len(stores) or output[pos+12:pos+12+44*count] != b''.join(stores):
            raise ValueError(f'{name} native ordered records changed')
        stats['observed_records'] += count
    if not init:
        mask = sum((v >> 31) << lane for lane, v in enumerate(source['boundary_xmm'][5]))
        sample = row['id'] // len(STAGES)
        if sample < 16 and mask != sample:
            raise ValueError(f'{name} mask {mask} lost')
        stats['masks'].add(mask)
        stats['groups'].add(row['group_count'])
        stats['rows'].add(row['active'])
    stats['cases'] += 1
    stats['original_stores'] += len(source['writes'])
    stats['published_stores'] += len(stores)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--count', type=int, default=96)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run through tools/run_test.py')
    if args.count < 48 or args.count > 256:
        parser.error('Use 48 through 256 samples for each route')
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the English Xbox TU1.5 executable')
    image = Xbe(args.xbe)
    pins = {}
    for (start, end), required in PINS.items():
        found = digest(image.read(start, end - start))
        if found != required:
            raise ValueError(f'Original bytes changed at {start:x}')
        pins[f'{start:x}'] = dict(bytes=end-start, sha256=found)
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as temp:
        work = Path(temp)
        receipt = dict(scratch=temp, source_sha256=sources(), xbe_sha256=PIN, original_bytes=pins,
                       sanitizers=args.sanitizers, passed=False, retained_large_artifacts=[])
        args.report.parent.mkdir(exist_ok=True, parents=True)

        def save():
            args.report.write_text(json.dumps(receipt, indent=2) + '\n')

        rows, packet = cases(image, args.count)
        binary = work / 'probe'
        command = [args.compiler, '-std=c++20', '-O2', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
                   '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
                   '-Isrc', '-Iinclude', TEST, *SOURCES, *FEATURES, '-o', str(binary)]
        if args.sanitizers:
            command[1:1] = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        receipt.update(command=command, fixture_sha256=digest(packet))
        save()
        subprocess.run(command, cwd=ROOT, timeout=240, check=True)
        env = {k:v for k,v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        run = subprocess.run([binary], input=packet, capture_output=True, timeout=120, env=env)
        if run.returncode or len(run.stdout) != len(rows)*STRIDE:
            raise RuntimeError(run.stderr.decode()[-2000:] or 'Short native hull result')
        observed, receipt['physical'] = physical_original(image, rows, work,
            entries=(0x2f88d0, 0x30e930, 0x3079c0, 0x2e8d40, 0x3077f0),
            regions=((STACK, 4096), (SHAPE, 4096), (TABLES, 8192)),
            trace_calls=[dict(entry=at, arguments=n, gp=True, xmm=True)
                         for at, n in ((0x30e930, 5), (0x3079c0, 3), (0x2e8d40, 3), (0x3077f0, 2), (0x307983, 0))],
            trace_extended=True, capture_boundary_x87=True)
        receipt['native_sha256'] = digest(run.stdout)
        save()
        totals = {entry: dict(cases=0, complete_stack_matches=0, observed_records=0,
                              original_stores=0, published_stores=0, masks=set(), groups=set(), rows=set())
                  for entry in (*STAGES, *CONTROLS[1:])}
        flags = []
        for row, result in zip(rows, observed['cases'], strict=True):
            compare(row, result, run.stdout, totals[row.get('mode',row['entry'])], observed['cases'][1], flags)
        for entry, row in totals.items():
            if entry in STAGES and row['cases'] != args.count:
                raise ValueError(f'Missing direct route at {entry:x}')
            if entry in (0x30ee84, 0x30f458) and (
                    row['complete_stack_matches'] != args.count or row['masks'] != set(range(16))
                    or row['groups'] != set(range(1,33)) or row['rows'] != {1,2,3}):
                raise ValueError(f'Missing bare support coverage at {entry:x}')
            if not row['cases'] or row['complete_stack_matches'] != row['cases']:
                raise ValueError(f'Missing stack comparison at {entry}')
            for key in ('masks', 'groups', 'rows'):
                row[key] = sorted(row[key])
        receipt.update(stages={f'{entry:x}': totals[entry] for entry in STAGES},
                       controls={mode: totals[mode] for mode in CONTROLS[1:]},
                       all_stack_bytes_match=sum(r['complete_stack_matches'] for r in totals.values()) == len(rows),
                       original_cases=len(rows), direct_cases=len(STAGES)*args.count,
                       interrupted=sum(bool(row.get('stop')) for row in rows),
                       shift_af=flags, trace_stops=[hex(r['stop']) for r in rows if r.get('mode') == 'trace' and r['stop']],
                       alias_z=dict(address=hex(LOCAL-36), before='0xdeadbeef', output=hex(WORK+4)),
                       feature_private_stores={f'{pc:x}': [at, value] for pc, (at, value) in PRIVATE.items()},
                       scope='Solver entry through feature initialization and both first-shape support stages',
                       changed=[p for p,h in receipt['source_sha256'].items() if sha(ROOT/p) != h])
        receipt['passed'] = not receipt['changed'] and receipt['all_stack_bytes_match']
        save()
        print(json.dumps(dict(passed=receipt['passed'], cases=len(rows), complete_stack=receipt['all_stack_bytes_match'])))
    return 0 if receipt['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
