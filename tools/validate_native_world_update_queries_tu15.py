#!/usr/bin/env python3
"""Compare TU1.5 update and scene frames against the original World ABI and cursor."""

import native_world_update_queries_replacements as binding
from native_tu15_update_validation import validate

UNITS = {
    'src/physics/physics_live_support_tu15_generated.cpp': 'live',
    'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp': 'death',
    'src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp': 'engine',
    'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp': 'scene',
}
CODE = {
    '306200': '8b4424048b5110403bc27c0383c8ffc20400',
    '306220': '8b410c8b4c24048b04c8c20800',
    'a3850': '33c0c3',
    'b8760': '8338ff740d66837806ff7406b801000000c333c0c3',
    '186c10': '8bc18b480c85c974108da424000000008bc18b480c85c975f7c3',
    '2e8fc0': '8bc18b4c240466c740060100c740080000000089480cc700a0134600c20400',
    '2e9640': ('558bec83e4f083ec408b45148b5510508b450c528b5508508b411052508d4c2414e8ba0902008be55d'
               'c21000'),
    '305b60': ('83ec108b4424188b5008895424088b510c8944240c8b40048914248bca8b54241c528d542404528b54'
               '241c8944240c8b0152ff502483c410c20c00'),
    '31cae0': 'b809000000c3',
    '1e27f0': '8bc166c7407cffffc3',
    'c1600': '8b0dd0cb4e008b514425ffff00008d04408b44820833c96683b812010000ff0f95c18ac1c3',
    'ad390': 'b808000000c3',
    '315cb0': ('568bf18b4e0885c9741f56e8100900008b46448a482984c9750f837824ff74098b4e0850e867100000'
               '5ec3'),
    '3165d0': ('53568bf18b860c01000033db85c00f8e92000000578b7c24108da424000000008b8608010000393c98'
               '756b8b960c01000033c085d27e158b8e080100008d4900393974464083c1043bc27cf483caff8b860c'
               '0100004889860c0100008bc88b86080100008b0c88890c9066ff4f0666837f0600752157e805cef6ff'
               '83c40484c0740c66c747060100eb0c8bd0ebc18b176a018bcfff128b860c010000433bd80f8c7bffff'
               'ff5f5e5bc20400'),
}


# In 31661C a matching slot cannot disappear between reads of the same
# table. That site is unreachable in each of the two removal tests.
if __name__ == '__main__':
    validate(__doc__, __file__, 'tests/native_tu15_update_queries_frame_tests.cpp',
             binding, UNITS, CODE, 231,
             ('physics/runtime/native_tu15_update_queries_frame.hpp',
              'gp[0] + 0x7c, 2, 0xffff', 'gp[0] + 0x7c, 2, 0xfffe'))
