#!/usr/bin/env python3
"""Compare native render records and decorator dispatch to the TU1.5 instruction stream."""
import re

import native_render_records as binding
from native_tu15_update_validation import validate, memory_arithmetic

UNITS = {
    'src/rendering/shadows/source_shadow_frame_tu15_generated.cpp': 'shadow',
    'src/rendering/effects/source_effect_particle_draw_tu15_generated.cpp': 'particle',
}
# The hash covers the skipped alignment LEA at 416FD as well as the 215
# reachable decorator instructions. The fixture compares all reachable PCs.
CODE = {
    '1e2b0': [(0x1e2b0, 57, '10032e81c44d2976d14806c2ee457aba2ce9b9a7bfa3b0ac1fb71dd15adcf6e0')],
    '41630': [(0x41630, 826, 'cefaedb2f5ee79c7900643169e9cad931668b65861caa2e62f904ce9ef819e64')],
    '22ace0': [(0x22ace0, 10, '7442fa7440c4b43c183ef38e7c1376cf3bb61a6bbebd67ca7a87e5a95695e2d7')],
}


def prepare(entry, source, image, sites):
    if entry != '41630':
        return source
    # Preserve the physical destination on NaN inputs to ADDSS and MULSS.
    source, count = re.subn(r'(_mm_(?:add|mul)_ss\([^;\n]+)selected\((0x(?:38|3c|40|46aa28)u),s\.image\)',
                            r'\1\2', source)
    assert count == 4
    return memory_arithmetic(source, image, sites, 4)


if __name__ == '__main__':
    validate(__doc__, __file__, 'tests/native_tu15_render_records_tests.cpp',
             binding, UNITS, CODE, 235,
             ('rendering/native_tu15_render_records.hpp', 'gp[eax]+12,1', 'gp[eax]+13,1'),
             prepare=prepare, constants=[(0x46a120, '00008040'), (0x46aa28, '8180003d')],
             headers=['src/physics/runtime/native_tu15_observed_contact_frame.hpp',
                      'src/physics/runtime/native_tu15_portal_predicate_leaves.hpp',
                      'src/physics/runtime/native_tu15_register_block.hpp',
                      'src/rendering/world/native_tu15_decorator_producer.hpp',
                      'tests/native_tu15_decorator_producer_cases.inc',
                      'tests/native_tu15_observed_frame_cases.hpp'])
