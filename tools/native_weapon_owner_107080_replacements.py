"""Bind the shared TU1.5 weapon-owner query in both owning units."""

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


ENTRY = '107080'
INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_owner.hpp"\n'
CANONICAL = 'df8d63fa87e9cded6928521ebfbe94958fc846ce0fed8cb494498a0b57c9c1ab'
PREPARED = 'aae057b539e7a7359501006f32bddcdf6767427d61bb2c068f4a2e3f6039af01'
RESOLVERS = {
    'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61',
    '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75',
}
NATIVE = ('static void run_107080(WorldState &s) {\n'
          '    halo2::native_tu15_weapon_owner::resolve(s,\n'
          '        [](auto &v) { dispatch(v,0xbcdf0u,0x1070abu,false); });\n'
          + PARTITIONED_NATIVE_OWNER_END)


def install(canonical, output):
    original = function(canonical, 'run_' + ENTRY)
    prepared = function(output, 'run_' + ENTRY)
    if digest(original) != CANONICAL:
        raise ValueError('Canonical TU1.5 weapon-owner query changed')
    require_selected_identity(canonical, original, RESOLVERS)
    if prepared == NATIVE and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if digest(prepared) != PREPARED or INCLUDE in output:
        raise ValueError('Prepared TU1.5 weapon-owner query changed')
    return INCLUDE + output.replace(prepared, NATIVE, 1), [ENTRY]
