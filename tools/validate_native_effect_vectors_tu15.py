#!/usr/bin/env python3
"""Differential TU1.5 particle system and effect vector tests."""

import re

import native_effect_vectors_replacements as binding
from native_tu15_update_validation import memory_arithmetic, validate, ROOT

UNITS = {'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp': 'effects'}
CODE = {
    '178020': [(0x178020, 72, 'cf0c5ef3bedc5ce51b54f1e443752cd9c03e15216a17162aca99b7d83a474ab2')],
    '17ce40': [(0x17ce40, 966, 'e5b55c030f1f718a0f7eb3362712c9cfcfa1b5f3ba8c80cb491a9fe6b1130011')],
}


def prepare(entry, source, image, sites):
    if entry != '17ce40':
        return source
    # Fold only the offsets of these seven scalar operations. Check the
    # selector in the provider and the encoded operands in the executable.
    original = (ROOT / next(iter(UNITS))).read_text()

    def offset(match):
        prefix, word = match.groups()
        assert 'case ' + word + ':return ' + word + ';' in original
        return prefix + word

    folded = re.sub(r'(_mm_(?:mul|add)_ss\(s.xmm\[\d\],_mm_set_ss\(f\(r\(s.memory,\()'
                    r'selected\((0x[a-f0-9]+u),s.image\)', offset, source)
    return memory_arithmetic(folded, image, sites, 7)


if __name__ == '__main__':
    validate(__doc__, __file__, 'tests/native_tu15_effect_vectors_tests.cpp',
             binding, UNITS, CODE, 273,
             ('rendering/effects/native_tu15_effect_vectors.hpp',
              'store(0x17802e,gp[ecx]+28,4,gp[eax])', 'store(0x17802e,gp[ecx]+28,4,0)'),
             prepare=prepare, operations={'17ce40': 36},
             constants=[(0x46a0d0, '0000803f'), (0x46a0ec, '17b7d138')],
             headers=['src/physics/runtime/native_tu15_register_block.hpp',
                      'src/gameplay/native_tu15_x87_helpers.hpp',
                      'tests/native_tu15_observed_frame_cases.hpp'])
