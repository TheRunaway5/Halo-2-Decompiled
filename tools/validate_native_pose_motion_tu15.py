#!/usr/bin/env python3
"""Compare the pose motion solvers against their TU1.5 instructions and live ABI."""

import hashlib
import re

import native_physics_wake_replacements as wake
import native_tu15_sse_test_oracle as sse
import specialize_native_operands as operands
from native_tu15_update_validation import ROOT, memory_arithmetic as check_memory_operands

import native_pose_motion_replacements as binding
from native_tu15_update_validation import validate

UNITS = {'src/physics/physics_live_support_tu15_generated.cpp': 'live'}
CODE = {
    'c97e0': [(0xc97e0, 708, 'e293cf80ee45a2a199fad5a534d7022bbe91b29d100c0075f4ce245b193400e9')],
    'c9ab0': [(0xc9ab0, 374, '2d924f402bf809cd03f5fa314634b078d2f4759d1a6f0b1e77d7a09be51c1053')],
    'c9d20': [(0xc9d20, 2483, '2d7426898c4dfda0af72b54b5ec385fdd10400cd3717465c66fec8ef851bdfb1')],
}


def memory_arithmetic(entry, source, image, sites):
    count = {'c97e0': 6, 'c9ab0': 7, 'c9d20': 7, '30bd0': 2}[entry]
    changed = check_memory_operands(source, image, sites, count)
    if entry != 'c9d20':
        return changed

    # Include the actual provider's three x87 backends and both original
    # child bodies. The native parent reaches the existing native children.
    text = (ROOT / next(iter(UNITS))).read_text()
    functions = []
    for name, digest in (
            ('native_fpatan', '19772bcc99997a9061fc1f801b4e43949dbefff8e69b4df5c915170458890d33'),
            ('native_fcos', 'cf89f62db28bc71dd32f516c2c4f9cfaa508914770c6b8b8101b6869383cfb9c'),
            ('native_fsin', '610539eda393c4b305d8f76738a9ddd0408a21ede2fd054fdb1c7d8f4c05fe42')):
        body = re.search(r'^long double ' + name + r'\(.*?\n\}', text, re.S | re.M)[0]
        assert hashlib.sha256(body.encode()).hexdigest() == digest
        functions.append(body)
    for name, count, digest in (
            ('30bd0', 1, 'f008fad6a49d5842229fed6c7ddd2e59f49646346d6af437d5d438604bc90a66'),
            ('c9c30', 14, 'b9ec4a483be4bf2285171071f62853a35f95ec82f172ac41fa850193f2ad17a4')):
        body = wake.body(text, 'WorldState', name)[0]
        assert hashlib.sha256(body.encode()).hexdigest() == digest
        body = sse.original_arithmetic(body, image, sites, count)
        if name == '30bd0':
            body = memory_arithmetic(name, body, image, sites)
            functions.append(operands.INSTRUCTION.sub(r's.instruction_literal(\1);',
                                                       body.replace('run_30bd0', 'literal_30bd0')))
        else:
            changed = changed.replace('run_' + name, 'original_' + name)
        functions.append(body.replace('run_' + name, 'original_' + name))

    # The existing hardware x87 normalizer records precision exceptions
    # omitted by the generated child's arithmetic. Compare like-for-like in
    # both configurations with all x87 bits checked at the next child.
    functions.append(changed.replace('run_c9d20', 'original_direction').replace('run_30bd0', 'original_30bd0'))
    functions.append('void literal_direction(WorldState &s) {' +
                     binding.prefix('WorldState', entry).replace('run_30bd0', 'literal_30bd0') + '\n}')
    return '\n'.join(functions + [changed])


if __name__ == '__main__':
    validate(__doc__, __file__, 'tests/native_tu15_pose_motion_tests.cpp',
             binding, UNITS, CODE, 1008,
             ('physics/runtime/native_tu15_pose_motion.hpp',
              'save(0xc9801,gp[esi]+4,1)', 'save(0xc9801,gp[esi]+4,5)'),
             headers=('src/physics/runtime/native_tu15_live_object_updates.hpp',
                      'src/gameplay/weapons/native_tu15_projectile_normalize_vector.hpp',
                      'src/physics/runtime/native_tu15_portal_predicate_leaves.hpp',
                      'src/physics/runtime/native_tu15_matrix_leaves.hpp',
                      'src/physics/runtime/native_tu15_register_block.hpp'),
             constants=((0x46a0cc, '0000003f'), (0x46a0d0, '0000803f'), (0x46a0dc, '000080bf'),
                        (0x46a0ec, '17b7d138'), (0x46a11c, '00000040'), (0x46a120, '00008040'),
                        (0x46a180, '6f12833a'), (0x44923c, 'db0fc940'), (0x46a2ec, 'db0f4940'),
                        (0x46a30c, '17b7d1b8'), (0x46a488, 'db0f49c0'), (0x474d04, 'ecab4400'),
                        (0x44abec, '00' * 12)),
             operations={'c97e0': 22, 'c9ab0': 3, 'c9d20': 101}, prepare=memory_arithmetic)
