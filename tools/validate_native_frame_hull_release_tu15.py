#!/usr/bin/env python3
"""Compare both 317870 calls and their release boundaries with the TU1.5 image."""
import hashlib
import random
import re
import struct

import native_component_updates_tu15 as components
from native_physics_wake_replacements import body
from validate_native_frame_bound_reserve_tu15 import DATA, FS, REGIONS, STACK, physical_pair
from validate_native_frame_bound_sweep_tu15 import (CALLER, FILES as SWEEP, FLAGS as CONTROLS, ROOT,
                                                   ROUTES, WORLD, bindings as sweep_bindings, compare)

TEST = 'tests/native_tu15_frame_hull_release_tests.cpp'
FILES = (*SWEEP[1:], TEST, 'tools/validate_native_frame_hull_release_tu15.py',
         'tools/validate_native_frame_bound_reserve_tu15.py', 'tools/native_component_updates_tu15.py',
         'tools/native_physics_wake_replacements.py', 'include/halo2/detail/source_runtime_physical_guard.hpp',
         'src/physics/runtime/physics_solver_internal.hpp', 'src/physics/runtime/native_tu15_frame_tick.hpp',
         'include/halo2/physics_contact_runtime.hpp', 'include/halo2/physics_contact_record.hpp')
FLAGS = ('REFERENCE_FRAME_BOUND_RELEASE', 'REFERENCE_COMPONENT_UPDATES', *CONTROLS)
ARENA, OWNED, RETURN = 0x2e1110, 0x149e00, 0x31fc7c


def bindings(scratch):
    proof = sweep_bindings(scratch)
    live = (ROOT / CALLER).read_text()
    start = live.index('at(0x31fc5d)')
    end = live.index('\n        }\n        gp[ecx] = read(0x31fc7c', start)
    interval = live[start:end]
    if interval.count('native_frame_bound_sweep::release(s,') != 2 or interval.count('0x317870, dispatch)') != 2:
        raise ValueError('Missing release or fallback')
    if (ROOT / ROUTES).read_text().count('{0x317870u,0x313e50u,Module::World}') != 1:
        raise ValueError('Missing TU1.5 release route')
    source = (ROOT / WORLD).read_text()
    text, receipt = components.install(source, source)
    if '313e50' not in receipt or text.count('native_component_updates::release_edges(s, dispatch)') != 1:
        raise ValueError('Missing World release owner')
    # The installation above checks the complete original routine and
    # selector. Compile that body separately as a third, unbound control.
    world = body(source, 'ObservedWorldState', '313e50')[0]
    selector = re.search(r'^std::uint32_t selected\([^\n]+', source, re.M)[0]
    targets = set(re.findall(r'selected\((0x[0-9a-f]+u),s.image\)', world))
    if targets != {'0x37b938u', '0x487638u', '0x313ea0u', '0x313edau'}:
        raise ValueError('Wrong release constants')
    cases = [re.search(f'case {target}:return 0x[0-9a-f]+u;', selector)[0] for target in sorted(targets)]
    observers = source[source.index('struct ObservedWorldState :'):source.index('// END authenticated physics world')]
    generated = (observers + '\nWord selected(Word at, SourcePhysicsContactImage image) {\n'
                 '    if (image == SourcePhysicsContactImage::TitleUpdate15) switch(at) {\n' +
                 '\n'.join(cases) + '\n    }\n    throw std::runtime_error("Unknown release address");\n}\n'
                 'template<class Dispatch> void run(ObservedWorldState &s, Dispatch &dispatch) ' +
                 world[world.index('{'):] + '\n')
    (scratch / 'release_world.inc').write_text(generated)
    (scratch / 'caller.inc').write_text(interval)
    proof.update(world_313e50=components.UNITS['ObservedWorldState'][1]['313e50'][0],
                 private_reference_sha256=hashlib.sha256(generated.encode()).hexdigest(),
                 release_interval=hashlib.sha256(interval.encode()).hexdigest())
    return proof


def fixtures(image, repeats):
    rng = random.Random(0x317870)
    arena, owned = (struct.unpack('<I', image.read(0x45f4cc + slot, 4))[0] for slot in (0x28, 0x14))
    if (arena, owned) != (ARENA, OWNED):
        raise ValueError('Changed allocator slots')
    rows = []
    for rep in range(repeats):
        # Use both zero and matching boundaries. When the byte count wraps
        # to zero the original skips the boundary load entirely.
        for first, second, limit, heap in (
                (0, 0, 0, 0), (1, 3, 3, 0), (3, 8, 2, 0), (7, 9, 1, 0),
                (3, 5, 3, 1), (1, 2, 3, 2), (1, 2, 0, 0), (0, 2, 0, 0),
                (0, 0, 0, 1), (0x10000000, 5, 3, 0), (0xffffffff, 0x20000000, 0, 0),
                (0x1ffffffe, 0xf0000000, 3, 0), (0x20000000, 0x10000000, 2, 0),
                (0xffffff00, 0x20000000, 1, 1), (0x10000001, 0x10000002, 3, 2)):
            i = len(rows)
            banks = {at: bytearray(rng.randbytes(n)) for at, n in REGIONS}
            top = STACK + 0x800 + (rep % 4) * 4 + int(rep % 8 == 7)
            gp = [rng.getrandbits(32) for _ in range(8)]
            gp[4] = top
            struct.pack_into('<I', banks[FS], 0, top + 0x30)
            struct.pack_into('<I', banks[0x48c000], 0x938, DATA + 0x900)
            struct.pack_into('<I', banks[DATA], 0x900, DATA + 0xa00)
            struct.pack_into('<II', banks[DATA], 0x908, 0x10 if rep & 1 else DATA + 0xd00,
                             0xffffffd0 if rep & 2 else 0x1000)
            struct.pack_into('<I', banks[DATA], 0x914, DATA + 0x100 * limit if limit else 0)
            struct.pack_into('<I', banks[DATA], 0xa28, arena)
            struct.pack_into('<I', banks[DATA], 0xa14, owned)
            stop, accepted = RETURN, 0
            for slot, count in enumerate((first, second), 1):
                offset = 8 if slot == 1 else 0x1c
                storage = DATA + 0x100 * slot
                flags = (count & 0x7fffffff) | (0 if heap == slot else 0x80000000)
                struct.pack_into('<IIIII', banks[STACK], top - STACK + offset,
                                 DATA + 0xb00 + 32 * slot, 0, flags, storage, count)
                if stop == RETURN:
                    if ((8 * count + 15) & 0xfffffff0) and limit in (0, slot):
                        stop = arena
                    elif heap == slot:
                        stop = owned
                    else:
                        accepted += 1
            inputs = struct.unpack_from('<III', banks[STACK], top - STACK)
            rows.append(dict(id=i, entry=0x31fc5d, stop_before_entries=[RETURN, arena, owned], fs_base=FS,
                max_steps=200, return_pc=inputs[0], matrix=inputs[1], source=inputs[2], gp=gp, live_x87=[],
                accepted=accepted, stop=stop, direct=accepted if not top % 4 else 0,
                xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                before_fp=[0x27f | ((i % 4) << 10), i & 63, 0x1f80 | ((i % 4) << 13) | (i & 63)],
                banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
    return rows


def physical(image, rows, scratch):
    data, proof = physical_pair(image, rows, scratch, 0x317870, 0, [0x317877, 0x31787e, 0x317900])
    totals = {ARENA: 0, OWNED: 0, RETURN: 0}
    for row, result in zip(rows, data['cases'], strict=True):
        if (not result['completed'] or result['stopped_at'] != row['stop'] or not result['live_x87_unchanged'] or
                len(result['calls']) != min(2, row['accepted'] + 1)):
            raise ValueError('Incomplete release ' + str(row['id']))
        totals[row['stop']] += 1
        row.update(final_gp=result['boundary_gp'], final_eflags=result['boundary_eflags'],
                   final_xmm=result['boundary_xmm'], final_fp=result['after_fp'], writes=result['writes'])
        for bank, final in zip(row['banks'], result['banks'], strict=True):
            bank['after'] = final['after']
    proof.update(arena=totals[ARENA], owned=totals[OWNED], returned=totals[RETURN])
    return proof


if __name__ == '__main__':
    compare(__doc__, FILES, FLAGS, TEST, bindings,
            lambda image, pilot: fixtures(image, 1 if pilot else 8), physical)
