#!/usr/bin/env python3
"""Check the original TU1.5 sites and compare complete object update frames."""

import native_live_object_update_replacements as binding
from native_tu15_update_validation import validate

UNITS = {'src/physics/physics_live_support_tu15_generated.cpp': 'live'}
CODE = {
    '184920': [(0x184920, 331, 'bf436704467983bfdd91c12036f3b88824340ea3fa7905e126900804c5c0d33e')],
    '1eeb50': [(0x1eeb50, 215, '2592bc91e13084fdd88eb9f8c0a945c87c0af2e37b93cc8238cc2087eab1a707')],
    '1f47e0': [(0x1f47e0, 109, '5d70136d560d17490da33f1668864d1d539ddb278604a1ea6ad4774a030d74d7')],
    '1df5b0': [(0x1df5b0, 139, '4d2da34f9d873a69c073972f6eaf60f26797280638d6e84fe5925f2829bd82e3')],
    '1edd10': [(0x1edd10, 116, 'a4db42d36aedcd239e933b14527996b0dbd1f1bf997741984c7d516cf3a3b835')],
    '1d1e00': [(0x1d1e00, 170, '20afece881dffc4e1458d855cea63366d426565d20c6729e625bbeba99e9b2ae')],
    '1de810': [(0x1de810, 204, 'a8e23d76ca46e80cc1b6a79da7d1333b5feb6940629f6c7e4651e9acf5fb0f80')],
    '1ce720': [(0x1ce720, 134, 'fe702435ac6970b1cb4fd106f21a9098ed32d9d649998cfc6f37430f4eabed19')],
    '121e30': [(0x121e30, 120, '22901a545b2a8325969340a79d999086f9191175b07f1ce9b8958f8c37242ade')],
    '12f620': [(0x12f620, 101, '11f20db107508fb3e8227d48f3da42dd3641836d68898efc54d2522fa4e92cc1')],
    '184e20': [(0x184e20, 154, '372313ab7b31684bba32cdbae40996265b424ca40913424be43f79d5da6a1a5c')],
    'c9c30': [(0xc9c30, 227, '615baebc36dca0e079f9af9f39b442aa9555986504226c997ebdca0d7385a24f')],
}


if __name__ == '__main__':
    validate(__doc__, __file__, 'tests/native_tu15_live_object_updates_tests.cpp',
             binding, UNITS, CODE, 671,
             ('physics/runtime/native_tu15_live_object_updates.hpp',
              'gp[eax] + 64, 4, gp[edx]', 'gp[eax] + 64, 4, gp[eax]'),
             headers=('src/physics/runtime/native_tu15_portal_predicate_leaves.hpp',
                      'src/physics/runtime/native_tu15_matrix_leaves.hpp',
                      'src/physics/runtime/native_tu15_register_block.hpp',),
             constants=((0x1edd84, '3cdd1e00 6add1e00 48dd1e00 54dd1e00 54dd1e00 6add1e00'),
                        (0x46a0ec, '17b7d138'), (0x46a148, '00007f43'), (0x46a0c4, '8180803b'),
                        (0x46a0d0, '0000803f'), (0x46a11c, '00000040'), (0x46a0cc, '0000003f')),
             operations={'c9c30': 14})
