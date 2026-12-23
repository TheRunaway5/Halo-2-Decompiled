#!/usr/bin/env python3
"""Check the original TU1.5 sites and compare complete retained collision frames."""

import native_live_hull_update_replacements as binding
from native_tu15_update_validation import validate

UNITS = {'src/physics/physics_live_support_tu15_generated.cpp': 'live'}
CODE = {
    '314710': [(0x314710, 190, '0f5b1405c5e21d7e2e073af4539c39463c772dab741285fc64e02cc0fd6c6b76')],
    '314ed0': [(0x314ed0, 166, '83ee5c2afa24ca5ee7696d9cb1d2714ad5258136aa33478aad846eabf645967f')],
    '3139f0': [(0x3139f0, 182, '8d272dfd389caabdec00dabc341447f99dd37396e7602902db2b65e2f6f78e3a')],
    '306ed0': [(0x306ed0, 129, 'b4d3a92ca21314d05434265b98ea14845eac70d2b412ab16f5a395b605b6774a')],
    '31fa20': [(0x31fa20, 57, '1404edf94214906e6e1db2617c91a9b29238284ad0b6ee4d9283dcb5553c18b6')],
    '31fb60': [(0x31fb60, 302, '1841a423cf3f433ef857f97f49906ebd72eed5b507ccfea21325f52236611c6f')],
    '31c7a0': [(0x31c7a0, 106, 'f40b06036aab905f7c1aec2e275876265db7bffad890b617fcf8a9551188b876')],
    '2e8b40': [(0x2e8b40, 336, '09924d94f68a0ca100274a6ed7c2d0199d6a430b97bbd0efbe926c43f8f50c85')],
    '3122f0': [(0x3122f0, 802, 'a880846e6c9b343ec372691358c46d8196b469fc03c47fd59846c170ab2126eb')],
    '2e7ff0': [(0x2e7ff0, 216, '0c24091a9a02fe06ec60f90fbae7bdcb4c33a86debd255d75068ad2d985aa126')],
    '2e7e20': [(0x2e7e20, 459, '53a7673fd09ad6c528b1f9d21eced6865607be55340d9abf9aad8205e1e9af60')],
}


if __name__ == '__main__':
    validate(__doc__, __file__, 'tests/native_tu15_live_hull_updates_tests.cpp',
             binding, UNITS, CODE, 915,
             ('physics/runtime/native_tu15_live_hull_updates.hpp',
              'gp[ecx] + 0x2104, 4, gp[edx]', 'gp[ecx] + 0x2104, 4, gp[eax]'),
             headers=('src/physics/runtime/native_tu15_matrix_leaves.hpp',
                      'src/physics/runtime/native_tu15_register_block.hpp',
                      'src/physics/runtime/native_tu15_portal_predicate_leaves.hpp',
                      'src/physics/runtime/native_tu15_solver_hull_barycentric_source_frame.hpp',
                      'src/physics/runtime/native_tu15_solver_hull_barycentric_frame.hpp',
                      'include/halo2/native_tu15_solver_hull_barycentric_kernel.hpp',),
             constants=((0x46a0d0, '0000803f'), (0x46a0e8, '00000000'), (0x46a25c, '00008035')),
             operations={'306ed0': 5, '2e8b40': 10, '3122f0': 30, '2e7e20': 22, '2e7ff0': 8})
