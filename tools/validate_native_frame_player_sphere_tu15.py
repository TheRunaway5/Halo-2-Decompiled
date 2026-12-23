#!/usr/bin/env python3
"""Compare the TU1.5 player query's prepared public owners with unmodified Xbox instructions.

Start at 150829 inside 1503D0. Stop at the corresponding return to 15082F
or immediately before a selected original read. In the port only, omit
that read's bytes from the memory bank. Require the same instruction,
write prefix, registers and floating-point state, even on an exception.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

import validate_native_sphere_flood_transfer_tu15 as f

R = Path(__file__).resolve().parents[1]
TEST = 'tests/native_tu15_frame_player_sphere_transfer_tests.cpp'
TOOL = 'tools/validate_native_frame_player_sphere_tu15.py'
# Read ordinals in the first original case. The observer supplies the actual
# address and instruction. Include both recursive calls and repeated list reads.
STOP_SETS = {
    'standard': (9, 13, 16, 19, 21, 237, 270, 351, 356),
    'player': (*range(1, 10), 350, 351, 353, 355, 356, 359, 369, 371),
    'combat': (13, 16, 231, 232, 233, 234, 236, 237, 240, 246, 250, 252, 254, 256,
               264, 265, 266, 267, 269, 270, 273, 279, 289, 294, 297, 303, 307, 309, 311, 313,
               322, 327, 330, 336),
    'shadow': (19, 21, *range(26, 32), *range(38, 48), 49, 51, 53, 55, 57, 71, 75, 76, 81,
               83, 84, 86, 87, 89, 90, 92, 93, 156, 157, 158, 160, 161, 169, 171, 179, 181, 182,
               200, 202, 210, 212, 213),
}
STOP_SETS['all'] = tuple(sorted({i for group in STOP_SETS.values() for i in group}))
STOP_SETS['rounded-plane'] = tuple(range(41, 48))
CONTROLS = {
    'direct': (),
    'without_player': ('FRAME_PLAYER_SPHERE',),
    'without_flood': ('FRAME_SPHERE_FLOOD',),
    'checked': ('PLAYER_UNIT_SEARCH', 'OBJECT_SPHERE_QUERY', 'BSP_CLUSTER_FLOOD', 'MATRIX_LEAVES'),
    'checked_player': ('PLAYER_UNIT_SEARCH',),
    'checked_combat': ('OBJECT_SPHERE_QUERY',),
    'checked_shadow': ('BSP_CLUSTER_FLOOD',),
    'checked_predicate': ('MATRIX_LEAVES',),
    'scalar_plane': ('PORTAL_PLANE_READS',),
}

pages = (*f.PAGES, 0x456000, 0x4f5000, 0x61002000, 0x61003000)
combat = f.SP - 0x100
start = combat + 0x74
pool = 0x61002000
player, headers, datums = pool + 0x100, pool + 0x400, pool + 0x500
unit, found, child = pool + 0x1000, pool + 0x1200, pool + 0x1400
table = 0x61001200


def rows(image, count, rounded_plane=False):
    for n, row in enumerate(f.cases(image, count)):
        banks = {v['address']: bytearray.fromhex(v['before']) for v in row['banks']}
        for p in pages:
            banks.setdefault(p, bytearray(4096))

        def put(at, value, width=4):
            b = banks[at & ~4095]
            o = at & 4095
            b[o:o + width] = value.to_bytes(width, 'little')

        def get(at):
            return struct.unpack_from('<I', banks[at & ~4095], at & 4095)[0]

        def bits(value):
            return struct.unpack('<I', struct.pack('<f', value))[0]

        # Use the original margin, cluster links and projection constants.
        # The query can accept both lists and append a child. No object type
        # here should invoke the separate item pickup owner 1538B0.
        put(0x456918, int.from_bytes(image.read(0x456918, 4), 'little'))
        put(0x4f54f4, pool)
        put(pool + 0x44, player)
        put(player + 0x2c, 0x3456000a)
        put(0x4ecbd0, headers)
        put(headers + 0x44, datums)
        put(datums + 8 + 12*10, unit)
        put(unit + 0x14, 0xffffffff)
        put(unit + 0x2c, get(0x61001004) & 65535 if n % 12 != 8 else 0xffff)
        put(unit + 0x3c, bits(-.3 if n % 12 == 9 else .70))
        if rounded_plane and n == 0:
            # A unit normal under PC24. The product at 14CECB and both
            # subsequent sums round up. Each intervening FLD clears C1.
            for i, value in enumerate((.01, .3, .01)):
                put(unit + 0x30 + 4*i, bits(value))
            for i, value in enumerate((.71, .7, .0768117681145668)):
                put(0x61000a00 + 4*i, bits(value))
        put(found + 0xaa, 7, 1)
        put(found + 0x10, 0xffffffff if n % 4 else 0x34560008)
        put(datums + 8 + 12*8, child)
        put(child + 0xaa, 11, 1)
        put(child + 0x10, 0xffffffff)
        put(child + 0xc, 0xffffffff)
        for i in range(2 + n % 4):
            put(datums + 8 + 12*i, found)
            for k in range(2):
                record = table + 0x300*k + 0x100 + 0x20*i
                put(record + 12, 7 if (i + n) % 5 != 4 else 0, 1)
        row['gp'][4:6] = [start, 0x12340000]
        if n % 13 != 12:
            row['before_fp'][1] &= ~0x3800
        row.update(entry=0x150829, return_pc=get(start), matrix=get(start+4), source=get(start+8),
                   stack_arguments=[], stop_pc=0x15082f, name=f'player-sphere-{n}',
                   banks=[dict(address=p, before=b.hex()) for p, b in banks.items()])
        yield row


def capture(image, work, count, stops):
    base = list(rows(image, count, stops == STOP_SETS['rounded-plane']))
    faults = [dict(base[0], id=count+i, name=f'player-read-{ordinal}',
                   fault=dict(phase='before_read', ordinal=ordinal)) for i, ordinal in enumerate(stops)]
    cases = base + faults
    result, proof = f.physical_original(
        image, cases, work,
        entries=(0x1503d0, 0x153360, 0xbd080, 0xba970, 0xbaa40, 0x14d0e0, 0x14cea0, 0x123210, 0x243450),
        regions=tuple((p, 4096) for p in pages),
        trace_calls=[dict(entry=p, arguments=n, gp=True, xmm=True)
                     for p, n in ((0x153360, 1), (0xbd080, 7), (0x14d0e0, 5), (0x14cea0, 1))],
        trace_extended=True, capture_boundary_x87=True)
    return cases, result['cases'], proof

def player_physical(image, work, count, stops):
    # These two MOVSX reads follow a nonzero shift with AF undefined.
    shift = image.read(0x14cfa9, 16).hex()
    if shift != 'd1e00fbf888cac44000fbf908eac4400':
        raise ValueError('Expected SHL EAX,1 followed by MOVSX ECX and MOVSX EDX')
    cases, data, proof = capture(image, work, count, stops)
    proof['shift'] = dict(instruction=0x14cfa9, original_bytes=shift, following_reads=[0x14cfab, 0x14cfb2],
                          i386_undefined_bit=0x10, required_port_af=0,
                          reference='https://cdrdv2-public.intel.com/835781/325462-sdm-vol-1-2abcd-3abcd-4.pdf#page=1829')
    n_stores = floods = predicates = 0
    boundaries = {}
    expected = [0x150829, 0x15082a, 0x15338e, 0x1533b6, 0x1533b7, 0x1533b8, 0x1533be, 0x1533bf,
                0x1533c0, 0x1533c8, 0x1533cc, 0x1533cd, 0x1533d2, 0x1533d4]
    for row, end in zip(cases, data, strict=True):
        if row['id'] != end['id']:
            raise ValueError('Original player cases out of order')
        calls = end['calls']
        writes = [[v['instruction'], v['address'], v['before'], v['written']] for v in end['writes']]
        if 'fault' in row:
            i = row['fault']['ordinal']
            event = data[0]['reads'][i]
            addr, width, pc = (event[key] for key in ('address', 'bytes', 'instruction'))
            if stops == STOP_SETS['rounded-plane']:
                rounded = pc in (0x14cece, 0x14ced6, 0x14cedc)
                if bool(end['after_fp'][1] & 0x200) != rounded:
                    raise ValueError(f'Original C1 at {pc:x} did not exercise the rounding transition')
            if (end['completed'] or end['boundary'] != dict(phase='before_read', **event)
                    or end['reads'] != data[0]['reads'][:i] or writes != cases[0]['writes'][:len(writes)]):
                raise ValueError(f'Original stopped at a different boundary for read {i}')
            if any(r['address'] < addr + width and addr < r['address'] + r['bytes'] for r in end['reads']):
                raise ValueError(f'Read {i} is not the first access to its fault bytes')
            if any(a < addr + width and addr < a + len(value)//2 for _, a, _, value in writes):
                raise ValueError(f'Read {i} has an earlier overlapping write')
            row.update(fault_pc=pc, skip=[addr, width], name=f'player-fault-{pc:x}-{i}')
            boundaries[row['name']] = dict(read=i, address=addr, width=width, instruction=pc, stores=len(writes),
                                           gp=end['boundary_gp'], eflags=end['boundary_eflags'],
                                           xmm=end['boundary_xmm'], fp=end['after_fp'], x87=end['boundary_x87'])
        elif (not end['completed'] or not end['live_x87_unchanged'] or end['boundary_x87']
              or end['boundary_gp'][4] != start or len(calls) < 2):
            raise ValueError(f'Unreached player return {row["name"]}')
        if (calls[0]['entry'] != 0x153360 or calls[0]['arguments'] != [row['gp'][5]]
                or calls[0]['gp'][4] != combat + 0x6c):
            raise ValueError('Player search entry changed')
        if len(calls) > 1:
            if (calls[1]['entry'] != 0xbd080 or calls[1]['gp'][4] != combat or
                    calls[1]['arguments'][:4] != [0, 0x89c, unit + 0x28, unit + 0x30] or
                    calls[1]['arguments'][5:] != [combat + 0x2c, 16] or
                    [w[0] for w in writes[:len(expected)]] != expected):
                raise ValueError('Player sphere inputs or stores changed')
            row['combat'] = calls[1]
        if len(calls) > 2:
            if calls[2]['entry'] != 0x14d0e0 or calls[2]['gp'][4] != combat - 0x448:
                raise ValueError('Player flood entry changed')
            row['shadow'] = calls[2]
        n_stores += len(writes)
        floods += sum(c['entry'] == 0x14d0e0 for c in calls)
        predicates += sum(c['entry'] == 0x14cea0 for c in calls)
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], x87=end['boundary_x87'], writes=writes)
    proof.update(normal=count, stopped=len(stops), floods=floods, predicates=predicates, ordered_stores=n_stores,
                 boundaries=boundaries,
                 scope='150829 to 15082F through 153360, BD080, BA970, BAA40, 14D0E0, 14CEA0, 123210, 243450',
                 case_sha256=hashlib.sha256(json.dumps(cases, sort_keys=True).encode()).hexdigest())
    return cases, proof


def prepare_player(work):
    source_unit = 'src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp'
    generated, proof = f.prepare(work)
    generated = [p for p in generated if p.name != 'scene_device_constructor.cpp']
    raw = (R / source_unit).read_text()
    prepared, receipt = f.specialize(raw)
    if f.specialize(raw) != (prepared, receipt):
        raise ValueError('Multiplayer preparations disagree')
    headers_to_include = ['physics/runtime/physics_world_runtime_internal.hpp',
                          'physics/runtime/native_tu15_normalize_vector_bridge.hpp',
                          'gameplay/multiplayer/native_tu15_player_unit_search.hpp',
                          'halo2/source_multiplayer_engines_tu15.hpp']
    parts = [*(f'#include "{p}"' for p in headers_to_include),
             'namespace halo2 { namespace { using namespace physics_world_runtime_detail;',
             re.search(r'struct LiveState : .*?using WorldState=LiveState;', prepared, re.S)[0],
             re.search(r'std::uint32_t sign_extend\(.*?\n\}', prepared, re.S)[0]]

    def digest(value):
        return hashlib.sha256(value.encode()).hexdigest()

    # Authenticate the complete owners and their dispatcher before extracting
    # just the two 1503D0 instructions between the original capture boundaries.
    dispatch = re.search(r'^static void dispatch\(WorldState .*', prepared, re.M)[0]
    plain = f.sphere.body(raw, '153360')
    owner = f.sphere.body(prepared, '153360')[0]
    phase = f.sphere.body(prepared, '1503d0')[0]
    if (digest(dispatch) != '073627f25efd9244cefb5605adab76ae6ba1cbe099d3e98d6e55abc0042b47e4' or
            'case 0xbd080u' in dispatch or not dispatch.endswith('default:s.required(site,target,tail);return;}}') or
            f.sphere.digest(plain) != 'bed5098ecd3e506f75bfdd23d657d4dd84335d1bd0162b949781b977a618d84f' or
            digest(owner) != 'cf56bac79745a8ddfe0be3c2ed59c6bfbbd1ac6d062085f63d5962b3129984de' or
            digest(phase) != '5001c85a68448e4e6f56a4b8d5d9f4aaea7534beb57905664bd144d44a999307'):
        raise ValueError('Multiplayer ownership or caller changed')
    site = re.search(r'^L150829: .*?\ns\.instruction_literal\(0x15082au\);.*', phase, re.M)[0]
    reference = re.search(r'void native_frame_misc_reference_153360\(WorldState &s\) \{.*?\n\}', prepared, re.S)[0]
    if digest(reference) != '1cd532eedc6f6fb3299f991cee5bacdfa4e9bdbd2597504bcdc189248818ccdd':
        raise ValueError('Multiplayer reference body changed')
    parts.extend([dispatch.split('{', 1)[0] + '{' + dispatch[dispatch.rindex('s.required('):-1],
                  'static void run_1538b0(WorldState &) {throw std::runtime_error("Outside of player probe");}',
                  reference, owner, 'static void run_1503d0(WorldState &s) {\n' + site + '\n}', '}'])
    public = re.search(r'void source_run_multiplayer_engines_tu15\(M &m,.*?\n\}', prepared, re.S)[0]
    branch = 'case 0x1503d0u:run_1503d0(s);break;'
    if public.count(branch) != 1:
        raise ValueError('Player entry changed')
    parts.extend([public[:public.index('\ncase ')] + '\n' + branch + '\n'
                  + public[public.index('        default:throw'):], '}'])
    source = work / 'multiplayer.cpp'
    source.write_text('\n'.join(parts) + '\n')
    world = (R / f.WORLD).read_text()
    block = world[world.index('if(source_multiplayer_engines_tu15_owns_entry(c.target))'):]
    binding = re.search(r'            std::optional<native_frame_player_sphere::Scope> player_sphere;.*?'
                        r'player_sphere.emplace\(effect_frame_owner\(\),services\(\),this,valid_frame_transfer,a.gp\[4\],fp\);',
                        block, re.S)[0]
    (work / 'player_world.inc').write_text(binding + '\n')
    proof['multiplayer'] = dict(preparations=2, installed_sha256=digest(prepared), extracted_sha256=f.sha(source),
                                canonical_sha256=f.sphere.digest(plain), prepared_sha256=digest(owner),
                                site_sha256=digest(site), dispatcher_sha256=digest(dispatch), world_sha256=digest(binding))
    return [*generated, source], proof


SOURCES = tuple(dict.fromkeys((*f.SOURCES, TEST, TOOL, 'tools/native_frame_misc_replacements.py',
    'tools/native_frame_player_commands.py', 'src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp',
    'src/gameplay/multiplayer/native_tu15_player_unit_search.hpp',
    'src/gameplay/multiplayer/native_tu15_player_unit_search_systems.hpp',
    'include/halo2/source_multiplayer_engines_tu15.hpp', 'src/gameplay/native_tu15_small_queries_common.hpp',
    'src/physics/runtime/native_tu15_frame_player_sphere_kernel.hpp')))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--count', type=int, default=64)
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--fault-set', choices=STOP_SETS, default='standard')
    parser.add_argument('--mode', choices=CONTROLS, action='append')
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run through tools/run_test.py')
    if args.count < 1 or args.count > 128:
        parser.error('Choose 1 to 128 original player cases')
    if f.sha(args.xbe) != f.PIN:
        raise ValueError('Expected the English Xbox TU1.5 executable')
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as tmp:
        work = Path(tmp)
        receipt = dict(scratch=tmp, source_sha256={p: f.sha(R / p) for p in SOURCES}, xbe_sha256=f.PIN,
                       fault_set=args.fault_set, sanitizers=args.sanitizers, retained_large_artifacts=[],
                       modes={}, passed=False)
        def save():
            receipt['changed'] = [p for p, h in receipt['source_sha256'].items() if f.sha(R / p) != h]
            args.report.write_text(json.dumps(receipt, indent=2) + '\n')
        cases, receipt['physical'] = player_physical(f.Xbe(args.xbe), work, args.count, STOP_SETS[args.fault_set])
        save()
        fixture = work / 'rows.json'
        fixture.write_text(json.dumps(cases))
        generated, receipt['preparation'] = prepare_player(work)
        binary = work / 'probe'
        cmd = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
               '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
               '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
               *('-I' + str(R / p) for p in ('include', 'src', 'tests')), '-I' + tmp,
               *(str(R / p) for p in (TEST, *f.RUNTIME)), *map(str, generated), '-o', str(binary)]
        if args.sanitizers:
            cmd.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        receipt['compiler_command'] = cmd
        save()
        subprocess.run(cmd, check=True, timeout=720)
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        for mode in args.mode or CONTROLS:
            path = work / (mode + '.json')
            env = {**clean, f.STATS: '1', **{'HALO2_REFERENCE_' + k: '1' for k in CONTROLS[mode]}}
            out = subprocess.run([binary, fixture, path], capture_output=True, text=True, timeout=150, env=env)
            rec = receipt['modes'][mode] = dict(switches=CONTROLS[mode], code=out.returncode,
                                                stdout=out.stdout.strip(), stderr=out.stderr.splitlines()[-12:])
            if path.exists():
                parsed = json.loads(path.read_text())
                rec['mismatch'] = parsed['mismatch']
                rec['shift_af'] = parsed['shift_af']
                rec['total'] = {key: sum(v[key] for v in parsed['rows']) for key in (
                    'stores', 'calls', 'claims', 'returns', 'faults', 'shadows', 'shadow_faults')}
                rec['passed'] = (out.returncode == 0 and not rec['mismatch'] and len(parsed['rows']) == len(cases)
                                 and rec['total']['stores'] == receipt['physical']['ordered_stores'])
            print(mode, out.stdout.strip(), rec.get('total', {}), flush=True)
            if not rec.get('passed'):
                print(out.stderr[-1000:], file=sys.stderr)
            save()
        receipt['passed'] = all(item.get('passed') for item in receipt['modes'].values())
        save()
        if receipt['changed']:
            receipt['passed'] = False
            save()
    return 0 if receipt['passed'] else 1


if __name__ == '__main__':
    sys.exit(main())
