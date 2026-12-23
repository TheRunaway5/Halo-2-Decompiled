#!/usr/bin/env python3
"""Check both branches of the TU1.5 model lightmap hit against the original provider."""

from pathlib import Path
import re

import native_model_lightmap_hits as binding
from native_tu15_update_validation import validate, memory_arithmetic

UNITS = {
    'src/rendering/models/source_model_render_tu15_generated.cpp': 'model',
    binding.GAMEPLAY: 'combat',
}
CODE = {
    'd4350': [(0xd4350, 3130, 'e14d87dad8c620da64d62da6cdc8ac173c72af5590fdb8c6c4abd1390a96cc6c')],
}


def prepare(entry, source, image, sites):
    assert entry == 'd4350'
    # Use the generated provider's own FSTP32 implementation in the reference.
    original = (Path(__file__).resolve().parents[1] / next(iter(UNITS))).read_text()
    spill, = re.findall(r'^std::uint32_t native_single_spill\([^\n]+?\{.*?^\}', original, re.S | re.M)
    assert spill in (Path(__file__).resolve().parents[1] / binding.GAMEPLAY).read_text()
    assert source.count('native_single_spill(') == 2
    source, count = re.subn(r'(_mm_(?:add|mul)_ss\([^;\n]+)selected\((0x(?:2c|30|4)u),s\.image\)',
                            r'\1\2', source)
    assert count == 3
    return spill + '\n' + memory_arithmetic(source, image, sites, 3)


if __name__ == '__main__':
    validate(__doc__, __file__, 'tests/native_tu15_model_lightmap_hit_tests.cpp',
             binding, UNITS, CODE, 826,
             ('rendering/models/native_tu15_lightmap_hit.hpp', 'frame.store(0xd4367,gp[esp]+0x24,4,2)',
              'frame.store(0xd4367,gp[esp]+0x24,4,1)'),
             operations={'d4350': 64}, prepare=prepare,
             constants=[(0x46a0cc, '0000003f'), (0x46a0d0, '0000803f'), (0x46a0dc, '000080bf'),
                        (0x474d10, '40ac4400'), (0x44ac40, '00000000000000000000803f'),
                        (0x474c8c, '4cab4400'), (0x44ab4c, '0000803f0000803f00000000'),
                        (0x474c94, '6cab4400'), (0x44ab6c, '0000803f85ebd13e3333333f'),
                        (0x46a160, '80008037'), (0x46a11c, '00000040'),
                        (0x46a7a0, 'ae47e13d'), (0x46a79c, '3d0a173f'),
                        (0x456918, '9a99993e'), (0x46a0ec, '17b7d138')],
             headers=['src/physics/runtime/native_tu15_register_block.hpp',
                      'src/physics/runtime/native_tu15_portal_predicate_leaves.hpp',
                      'src/rendering/models/native_tu15_model_bitmap.hpp',
                      'src/rendering/models/native_tu15_lightmap_hit_frame.hpp',
                      'src/rendering/models/native_tu15_lightmap_bsp_hit.hpp',
                      'src/rendering/models/native_tu15_lightmap_object_hit.hpp',
                      'src/rendering/models/native_tu15_lightmap_hit_color.hpp',
                      'tools/native_model_bitmap_instructions.py',
                      'tests/native_tu15_lightmap_bsp_hit_cases.inc',
                      'tests/native_tu15_lightmap_object_hit_cases.inc',
                      'tests/native_tu15_lightmap_hit_color_cases.inc',
                      'tests/native_tu15_observed_frame_cases.hpp'])
