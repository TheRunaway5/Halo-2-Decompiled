#!/usr/bin/env python3
"""Compare the three unobserved effect call intervals with unchanged TU1.5 instructions."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess

import native_frame_effect_update as update
import native_frame_misc_replacements as misc
from oracle_smg_firing_1_1 import Xbe
from specialize_native_operands import specialize
from validate_native_tu15_prt_helpers import PIN, physical_original

ROOT = Path(__file__).resolve().parents[1]
DEATH = 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
CALLER = 'src/gameplay/weapons/native_weapon_effect_event_frame_tu15_internal.hpp'
TEST = 'tests/native_tu15_frame_effect_children_tests.cpp'
UNITS = (TEST, 'src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
         'src/assets/cache_file_snapshot.cpp')
FILES = (*UNITS, DEATH, CALLER, 'tools/validate_native_frame_effect_children_tu15.py',
         'tools/validate_native_tu15_prt_helpers.py', 'tools/native_frame_effect_update.py',
         'tools/native_frame_misc_replacements.py', 'tools/specialize_native_operands.py',
         'src/gameplay/units/native_tu15_effect_follow.hpp', 'src/gameplay/units/native_tu15_effect_parts.hpp',
         'src/gameplay/units/native_tu15_effect_parts_systems.hpp',
         'src/gameplay/objects/native_tu15_object_scalar_transfer_kernel.hpp',
         'include/halo2/native_tu15_object_body_kernel.hpp', 'src/runtime/source_runtime_write_protection.inc',
         *(f'src/physics/runtime/native_tu15_frame_effect_{name}.hpp' for name in (
             'body', 'body_kernel', 'update', 'update_state', 'update_kernel', 'transfer',
             'transfer_kernel', 'event_kernel', 'parts_kernel')))
REGIONS = ((0x4ec000, 4096), (0x4f0000, 4096), (0x4f5000, 4096), (0x4f7000, 4096),
           (0x51d000, 4096), (0x13000000, 12288), (0x600ef000, 8192))


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def fixtures(variants):
    rows = []
    rng = random.Random(0x17c239)
    for repeat in range(variants):
        for entry in (0x17c236, 0x17c3b6, 0x17c558):
            for mode in range(13):
                banks = {address: bytearray(n) for address, n in REGIONS}
                root = 0x600f0000
                banks[root - 4096][:] = rng.randbytes(8192)
                parts = entry == 0x17c236
                light = entry == 0x17c558
                sp = root - (60 if parts else 48)
                direct = mode != 10
                if not direct:
                    sp -= 1
                gp = [rng.getrandbits(32) for _ in range(8)]
                gp[4] = sp

                def put(address, value, n=4):
                    for base, data in banks.items():
                        if base <= address <= base + len(data) - n:
                            data[address - base:address - base + n] = (value % (1 << (8 * n))).to_bytes(n, 'little')
                            return
                    raise ValueError(hex(address))

                put(root, 0x60300000)
                put(root - (32 if parts else 28), 0x179d74 if parts else 0x179d1d)
                pool, tags, body = 0x13000000, 0x13000100, 0x13000500
                if parts:
                    stop = {3: 0x158290, 4: 0x17bd40, 5: 0x17bb10, 8: 0x17bb10, 11: 0x17bb10}.get(mode, 0x17c23e)
                    definition, events, part, players, elements = (0x13000900, 0x13000b00, 0x13000c00,
                                                                   0x13000e00, 0x13001000)
                    gp[7] = (rng.getrandbits(16) << 16) | 1
                    gp[1] = (0x80000000, 0x7fa00333, 0xff800000, 0x3f400000)[repeat % 4] if mode != 12 else 0
                    put(0x4f720c, pool)
                    put(pool + 0x44, body - 0x190)
                    put(0x4f0414, tags)
                    put(body + 4, 0x8ffc0002)
                    put(body + 0x58, 0x92340022 if mode == 3 else -1)
                    put(tags + 40, definition)
                    put(definition + 24, events)
                    put(0x4f54f0, players)
                    put(players + 8, 1 if mode == 7 else 2, 2)
                    put(0x51df74, elements)
                    put(elements + 0x44, elements + 0x100)
                    count = {0: 0, 1: -1, 8: 2, 9: 2, 10: 0}.get(mode, 1)
                    put(events + 0x30, count)
                    put(events + 0x34, part)
                    if mode == 12:
                        # 17BF12 must see the scale written at 17C237.
                        put(definition + 24, sp - 8 - 0x30)
                    for i in range(max(count, 0)):
                        at = part + i * 0x38
                        if mode not in (3, 4):
                            slot = (i + (15 if mode == 11 else repeat)) % 16
                            put(body + 0x110 + slot * 8, at)
                            put(body + 0x114 + slot * 8, 0xa1130001)
                        put(at + 8, -1 if mode in (6, 9) else 2)
                        put(at + 12, (repeat + i) % 2, 2)
                        put(at + 16, 2 if mode == 2 or (mode == 8 and not i) else 1, 2)
                        put(at + 18, 1 if mode == 7 else 0, 2)
                else:
                    stop = 0x17c561 if light else 0x17c3bc
                    salt = (0x8001, 0x7fff, 0xfe20, 0x1)[repeat % 4]
                    row = body + 24
                    if mode == 8:
                        # The saved ESI creates the salt and the type.
                        row, salt, direct = sp - 12, 0xffff if not light else 2, False
                    datum = (salt << 16) | 2
                    if mode == 11 and light:
                        datum = 0xffffffff
                    if light:
                        gp[6] = datum
                    else:
                        gp[0], gp[6] = datum, 0xffffffff
                        if mode == 12:
                            gp[6] = 1  # synthetic mask miss at this instruction boundary
                    put(0x4ecbd0, pool)
                    put(pool + 0x38, {3: -1, 4: 2}.get(mode, 3))
                    put(pool + 0x24, 12)
                    put(pool + 0x44, row - 24)
                    put(row, {1: salt + 1, 2: 0}.get(mode, salt), 2)
                    put(row + 3, {5: 31, 6: 255, 12: 25}.get(mode, repeat + 3), 1)
                    put(row + 8, 0 if mode == 7 else rng.getrandbits(32))
                first, second, third = struct.unpack_from('<III', banks[root - 4096], sp - root + 4096)
                rows.append(dict(id=len(rows), name=f'{entry:x}-{mode}-{repeat}', mode=mode, direct=direct,
                    entry=entry, stop_before_entries=[stop], return_pc=first, matrix=second, source=third,
                    gp=gp, xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                    eflags=0x202 | (rng.getrandbits(12) & 0x8d5), live_x87=[],
                    before_fp=[0x37f | ((repeat % 4) << 10), (repeat << 11) | (repeat & 63),
                               0x1f80 | ((repeat % 4) << 13) | (repeat & 63)],
                    banks=[dict(address=base, before=data.hex()) for base, data in banks.items()]))
    return rows


def physical(image, rows, scratch):
    data, proof = physical_original(image, rows, scratch, entries=(0x17c140, 0x17c370, 0x17beb0, 0xbcdf0),
        regions=REGIONS, preserve_x87_prefix=True, capture_boundary_x87=True)
    stops = {}
    for row, end in zip(rows, data['cases'], strict=True):
        stop, = row['stop_before_entries']
        if not end['completed'] or end['stopped_at'] != stop or not end['live_x87_unchanged']:
            raise ValueError('Incomplete physical interval ' + str(row['id']))
        stops[hex(stop)] = stops.get(hex(stop), 0) + 1
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], stores=len(end['writes']))
        for bank, final in zip(row['banks'], end['banks'], strict=True):
            bank['after'] = final['after']
    proof['stopped_at'] = stops
    return proof


def bindings(scratch):
    canonical = (ROOT / DEATH).read_text()
    if update.digest(canonical) != update.DEATH or not all(
            misc.admitted(canonical, entry) for entry in ('17c370', '17beb0')):
        raise ValueError('Changed source owner')
    original = update.install
    refused = []

    def checked(source, prepared):
        for term in ('native_effect_parts_detail::bridge(s,',
                     'case 0x17beb0u:run_17beb0(s);break;',
                     'if(target==0x17bd40u){run_17bd40(s);return;}',
                     'if(target==0x17bb10u){run_17bb10(s);return;}',
                     'native_effect_follow_detail::bridge<true>(s,'):
            if prepared.count(term) != 1:
                raise ValueError('Unexpected binding ' + term)
            try:
                original(source, prepared.replace(term, term.replace('17', '19') if '17' in term else 'mutated'))
            except ValueError:
                refused.append(term)
            else:
                raise ValueError('Admitted changed owner ' + term)
        return original(source, prepared)

    try:
        update.install = checked
        prepared, _ = specialize(canonical)
    finally:
        update.install = original
    if len(refused) != 5:
        raise ValueError('Missing owner controls')
    # Retain the exact replay reference, ordinary fallback, adapter and
    # exported binding. These intervals have no qualified birth observer.
    body = misc.body(prepared, '17beb0')[0]
    bridge = body.index('    // BEGIN native frame misc 17beb0')
    if 'native_effect_runtime::firing<0x17beb0u,0x17c017u>' not in body[:bridge]:
        raise ValueError('Unexpected effect observer route')
    support = canonical[canonical.index('std::uint32_t sign_extend('):canonical.index('std::uint32_t canonical_branch(')]
    replay = prepared[prepared.index('// BEGIN native frame misc reference 17beb0'):
                      prepared.index('// END native frame misc reference 17beb0')]
    owner = support + replay + '\nstatic void run_17beb0(WorldState &s) {\n' + body[bridge:]
    (scratch / 'effect_children_owner.inc').write_text(owner)
    binding = update.export('parts', '17beb0')
    if prepared.count(binding) != 1:
        raise ValueError('Missing exported parts binding')
    (scratch / 'effect_children_binding.inc').write_text(binding)
    caller = (ROOT / CALLER).read_text()
    call = caller[caller.index('            const native_frame_effect_transfer::PartsCall parts'):
                  caller.index('        }\n        low(2, load<1>(0x17c23eu')]
    if 'invoke(0x17c239u, 0x17beb0u);' not in call or 'recheck(0x17c23eu);' not in call:
        raise ValueError('Missing caller or continuation')
    (scratch / 'effect_children_call.inc').write_text(call)
    return dict(prepared_sha256=update.digest(prepared), owner_sha256=update.digest(owner),
                caller_sha256=update.digest(call), binding_sha256=update.digest(binding), refused=refused)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--pilot', action='store_true')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or sha(args.xbe) != PIN:
        parser.error('Use tools/run_test.py and the original TU1.5 executable')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    evidence = dict(scratch=str(scratch), passed=False, retained_large_artifacts=[], xbe_sha256=PIN,
                    source_sha256={p: sha(ROOT / p) for p in FILES}, runs=[])
    try:
        evidence['bindings'] = bindings(scratch)
        rows = fixtures(1 if args.pilot else 4)
        evidence['physical'] = physical(Xbe(args.xbe), rows, scratch)
        fixture, exe = scratch / 'rows.json', scratch / 'children'
        fixture.write_text(json.dumps(rows, separators=(',', ':')))
        evidence['fixture_sha256'] = sha(fixture)
        command = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Isrc', '-Iinclude',
                   '-I' + str(scratch), '-DHALO2_NATIVE_FRAME_TICK=1', *UNITS, '-o', str(exe)]
        if args.sanitize:
            command[1:1] = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        evidence['build'] = command
        subprocess.run(command, cwd=ROOT, check=True)
        both = ('REFERENCE_FRAME_EFFECT_TRANSFER', 'REFERENCE_DIRECT_WRITE_FUSION')
        parts_only = ('REFERENCE_FRAME_EFFECT_PARTS_TRANSFER', 'REFERENCE_WEAPON_EFFECT_EVENT_ADVANCE',
                      'REFERENCE_FRAME_EFFECT_FIELDS', 'REFERENCE_EFFECT_PARTS', 'VERIFY_EFFECT_PARTS')
        body_only = ('REFERENCE_FRAME_EFFECT_BODY_TRANSFER', 'REFERENCE_EFFECT_FOLLOW',
                     'VERIFY_EFFECT_FOLLOW', 'REFERENCE_OBJECT_BODY')
        for flag in ('', *both, *parts_only, *body_only):
            env = dict(os.environ, HALO2_NATIVE_FRAME_TICK_STATS='1')
            for key in (*both, *parts_only, *body_only):
                env.pop('HALO2_' + key, None)
            if flag:
                env['HALO2_' + flag] = '1'
            parts, body = flag not in (*both, *parts_only), flag not in (*both, *body_only)
            argv = [str(exe), str(fixture), str(int(parts)), str(int(body))]
            proc = subprocess.run(argv, env=env, cwd=ROOT, text=True, capture_output=True)
            record = dict(command=argv, control=flag, status=proc.returncode, stderr=proc.stderr[-3000:])
            evidence['runs'].append(record)
            if proc.returncode:
                raise ValueError(proc.stderr[-2500:])
            record.update(json.loads(proc.stdout))
            expected = sum(row['direct'] and (parts if row['entry'] == 0x17c236 else body) for row in rows)
            if record['admitted'] != expected or record['fallback'] + expected != len(rows):
                raise ValueError('Missing caller interval ' + flag)
            if record['changed'] != 12 or not record['controls'] or not record['stopped']:
                raise ValueError('Missing argument mutation or negative controls')
            if args.pilot:
                break
        changed = [p for p, old in evidence['source_sha256'].items() if sha(ROOT / p) != old]
        if changed:
            raise ValueError('Changed inputs ' + str(changed))
        evidence['passed'] = True
    finally:
        args.report.write_text(json.dumps(evidence, sort_keys=True, indent=2) + '\n')
    print(f"{len(rows)} physical case pairs, {len(evidence['runs'])} modes, {args.report}")


if __name__ == '__main__':
    main()
