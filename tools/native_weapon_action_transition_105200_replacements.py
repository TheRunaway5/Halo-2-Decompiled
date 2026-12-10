"""Bind the source weapon action transition in DeathCycle and LiveSupport."""

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


ENTRY = '105200'
ORIGINAL_BODY_SHA256 = '8a9999d6ad6677dd2d277bd42e6bd6381178226217824909e9e2783c1e6d2602'
INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_action_transition.hpp"\n'
DEATH_RESOLVER = 'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61'
DEATH = ('e1a82852a37ff3bca8ab5595c7d6f735de69f1b556ef9a078fcb8a32d2e81a79',
         '87851694bb12c01457c45271efb6392b536df22b60eedb8cd48aba52f0f82e20')
LIVE = ('9cc1f951e96a0f51456185b5cc2c2514dce7559ec6e553cf9fb367adb941486f',
        'e701ed9fe6133abe8328397f74eb211eabd057ef0d8276eff41051864d7f0f6c')
LOCAL_LIVE_PROVIDERS = ('            if(target==0x1d5320u) { run_1d5320(v); return; }\n'
                        '            if(target==0x16b44au) { run_16b44a(v); return; }\n')


def replacement(live_support):
    return ('static void run_105200(WorldState &s) {\n'
            '    halo2::native_tu15_weapon_action_transition::run(s,\n'
            '        [](auto &v) { run_108f30(v); },\n'
            '        [](auto &v, std::uint32_t target, std::uint32_t site) {\n'
            + (LOCAL_LIVE_PROVIDERS if live_support else '') +
            '            dispatch(v,target,site,false);\n'
            '        });\n' + PARTITIONED_NATIVE_OWNER_END)


def install(canonical, output, *, live_support):
    original, prepared = (function(source, 'run_' + ENTRY) for source in (canonical, output))
    original_pin, prepared_pin = LIVE if live_support else DEATH
    if digest(original) != original_pin:
        raise ValueError('Canonical TU1.5 weapon action transition changed')
    if not live_support:
        require_selected_identity(canonical, original, {DEATH_RESOLVER})
    native = replacement(live_support)
    if prepared == native and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if digest(prepared) != prepared_pin or INCLUDE in output:
        raise ValueError('Prepared TU1.5 weapon action transition changed')
    return INCLUDE + output.replace(prepared, native, 1), [ENTRY]
