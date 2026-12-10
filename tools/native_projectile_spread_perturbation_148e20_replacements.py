"""Bind the complete TU1.5 projectile spread perturbation owner."""

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import digest, function
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


ENTRY = '148e20'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_spread_perturbation.hpp"\n'
ORIGINAL_BODY_SHA256 = '20d06c431cbc6d2cc2091f461039916714e04236c0cc40a8ec1af91b1ce25616'
CANONICAL = '06a5444166c6ba30f14773134d592d557f5cce05aebd367ec055419d97bf39e1'
PREPARED = '16418b576815ae151657e5dd28d098c9953016576b82f84059cadacb9042b9e6'
NATIVE = ('static void run_148e20(WorldState &s) {\n'
          '    halo2::native_tu15_projectile_spread_perturbation::perturb(\n'
          '        s, native_single_spill, native_fsin, native_fcos);\n'
          + PARTITIONED_NATIVE_OWNER_END)
LIVE_CANONICAL = 'fe2bc9364e4dfbf7d582b9a95cfa55e04b71acf1c023ea97f023306c7424ab34'
LIVE_PREPARED = 'cc4b91e3277eb0fcb21ae65d2a0200bb335600f3c445350bc2bf5cb5dffa3da0'
LIVE_INCLUDES = ('#include "gameplay/weapons/native_tu15_projectile_abi.hpp"\n' + INCLUDE)
LIVE_NATIVE = NATIVE.replace('s, native_single_spill,', 's, halo2::native_projectile_abi::round_single,')
LIVE_TRIG = {
    'native_fsin': '610539eda393c4b305d8f76738a9ddd0408a21ede2fd054fdb1c7d8f4c05fe42',
    'native_fcos': 'cf89f62db28bc71dd32f516c2c4f9cfaa508914770c6b8b8101b6869383cfb9c',
}


def install(canonical, output):
    entry = 'run_' + ENTRY
    original = function(canonical, entry)
    prepared = function(output, entry)
    if digest(original) != CANONICAL:
        raise ValueError('Canonical Sandbox TU1.5 spread perturbation changed')
    require_selected_identity(canonical, original, {RESOLVER_PIN})
    if prepared == NATIVE and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if digest(prepared) != PREPARED or INCLUDE in output:
        raise ValueError('Prepared Sandbox TU1.5 spread perturbation changed')
    return INCLUDE + output.replace(prepared, NATIVE, 1), [ENTRY]


def install_live(canonical, output):
    entry = 'run_' + ENTRY
    original = function(canonical, entry)
    prepared = function(output, entry)
    if ('void source_run_physics_live_support_tu15(' not in canonical or
            digest(original) != LIVE_CANONICAL or 'selected(' in original or
            any(digest(function(output, name)) != pin for name, pin in LIVE_TRIG.items())):
        raise ValueError('Canonical LiveSupport TU1.5 spread perturbation changed')
    if prepared == LIVE_NATIVE and output.count(LIVE_INCLUDES) == 1:
        return output, [ENTRY]
    if digest(prepared) != LIVE_PREPARED or INCLUDE in output:
        raise ValueError('Prepared LiveSupport TU1.5 spread perturbation changed')
    return LIVE_INCLUDES + output.replace(prepared, LIVE_NATIVE, 1), [ENTRY]
