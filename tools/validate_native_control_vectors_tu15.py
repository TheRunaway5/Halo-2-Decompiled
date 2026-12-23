#!/usr/bin/env python3
"""Compare TU1.5 player control vectors, direction and unit submission."""

import native_control_vectors_replacements as binding
from native_tu15_update_validation import validate

UNITS = {'src/physics/physics_live_support_tu15_generated.cpp': 'controls'}
CODE = {
    '152e80': [(0x152e80, 489, 'b3b4328cf9ffee51685d7cc725aa9c298fc6dfa8c948297f539d4301335e9adc')],
    '153070': [(0x153070, 317, 'f499b23cdb52bb9ed6f3b7391d8b006c0744b2a0a37c585c1e89c479fbe994c3'),
               (0x1531ab, 88, '400e75a8b3b52f631f104d0c61a24a3f66e00d799d7aa4895d908cca2962c640')],
}


if __name__ == '__main__':
    validate(__doc__, __file__, 'tests/native_tu15_control_vectors_tests.cpp',
             binding, UNITS, CODE, 231,
             ('gameplay/players/native_tu15_control_vectors.hpp',
              'store(0x15319c,gp[esp]+0x34,4,0x6000086)', 'store(0x15319c,gp[esp]+0x34,4,0x6000084)'),
             operations={'152e80': 22}, constants=[(0x46a0d0, '0000803f')],
             headers=['src/physics/runtime/native_tu15_register_block.hpp',
                      'src/gameplay/native_tu15_x87_helpers.hpp',
                      'tests/native_tu15_observed_frame_cases.hpp'])
