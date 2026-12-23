#!/usr/bin/env python3
"""Compare the lightmap query resources and probes with authenticated TU1.5 code."""

import re

import native_model_lightmap_queries as binding
from native_tu15_update_validation import validate, memory_arithmetic

UNITS = {
    'src/gameplay/units/source_combat_action_tu15_generated.cpp': 'combat',
    'src/physics/physics_live_support_tu15_generated.cpp': 'support',
    'src/rendering/models/source_model_render_tu15_generated.cpp': 'model',
    'src/rendering/effects/source_lens_draw_tu15_generated.cpp': 'lens',
    'src/rendering/shadows/source_shadow_frame_tu15_generated.cpp': 'shadow',
}
CODE = {
    'c19d0': [(0xc19d0, 151, '825d12fd7f6da889f285f53b08c19c014c9280f5cbfed765c45c7fb88e853407')],
    '1f7e00': [(0x1f7e00, 134, '28dd6a6a5d6094c2a656446bc4f828eedc3e91f902fcbe25018def6fc5e10c00')],
    '1f8040': [(0x1f8040, 56, '132521a52c916a2fa1ad32a21b19c6a2bb6996821043c823370fe0f0bfbde4c0')],
    '14da70': [(0x14da70, 470, '098a9d33183720e7a866bef2bb878c0ca3f50d3e68fa4dcf5da2abd2d4894794')],
    '1710f0': [(0x1710f0, 35, 'bf94b9c00ce156e958677ff34289a969b0cbf5f751ff2823c5e6f2a34a25ecb7')],
    'd42b0': [(0xd42b0, 155, '38a10abc75a4cac6b025c988ddd9399d082bd2bd785255d1bcfa258504adfe28')],
    '13a030': [(0x13a030, 52, '5a0f066dbbf28d8b8d7356b90953f66dd471f99d2673f8b82a81c5be9284f73a')],
    '130eb0': [(0x130eb0, 211, '5adbc4d5676fae2b26379d0c05facef1323515edea4dbb7cec93402f191735d0')],
}


def prepare(entry, source, image, sites):
    if entry != '14da70':
        return source
    # The first ADDSS has no displacement byte. Verify all three original
    # operands, keeping the same destination when either input is NaN.
    pc = '14dbec'
    assert image.read(int(pc, 16), 4) == bytes.fromhex('f30f580f') and pc not in sites
    sites[pc] = 'f30f580f'
    old = 's.xmm[1]=_mm_add_ss(s.xmm[1],_mm_set_ss(f(r(s.memory,(selected(0x0u,s.image)+s.gp[7]),4))));'
    assert source.count(old) == 1
    source = source.replace(old, '{const auto rhs=r(s.memory,s.gp[7],4);'
                            ' asm volatile("addss %1,%0" : "+x"(s.xmm[1]) : "m"(rhs));}')
    source, count = re.subn(r'(_mm_add_ss\([^;\n]+)selected\((0x[48]u),s\.image\)',
                            r'\1\2', source)
    assert count == 2
    return memory_arithmetic(source, image, sites, 2)


if __name__ == '__main__':
    validate(__doc__, __file__, 'tests/native_tu15_model_lightmap_tests.cpp',
             binding, UNITS, CODE, 422,
             ('rendering/models/native_tu15_lightmap_owner.hpp', 'store(0x130f3b,gp[edx]+0x1e,1,0)',
              'store(0x130f3b,gp[edx]+0x1e,1,1)'),
             operations={'14da70': 3}, prepare=prepare,
             constants=[(0x46a444, '0ad7a33c')],
             headers=['src/physics/runtime/native_tu15_register_block.hpp',
                      'src/gameplay/objects/native_tu15_factory_model_queries.hpp',
                      'src/physics/runtime/native_tu15_observed_contact_frame.hpp',
                      'src/physics/runtime/native_tu15_probe_surface_lookup.hpp',
                      'tests/native_tu15_probe_surface_cases.inc',
                      'src/rendering/models/native_tu15_model_bitmap.hpp',
                      'src/physics/runtime/native_tu15_frame_collision_ray.hpp',
                      'src/physics/runtime/native_tu15_collision_ray_arguments.hpp',
                      'src/physics/runtime/native_tu15_frame_geometry_read.hpp',
                      'src/rendering/models/native_tu15_lightmap_probes.hpp',
                      'src/rendering/models/native_tu15_lightmap_resources.hpp',
                      'tests/native_tu15_lightmap_probes_cases.inc',
                      'tests/native_tu15_lightmap_resources_cases.inc',
                      'tests/native_tu15_lightmap_owner_cases.inc',
                      'tests/native_tu15_observed_frame_cases.hpp'])
