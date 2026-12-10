"""Bind Sandbox's complete TU1.5 charged-target admission check."""

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import digest, function
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


ENTRY = '10b4b0'
INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_target_admission.hpp"\n'
ORIGINAL_BODY_SHA256 = 'c3b9f7c81468249e360f3b34c0f8b994ae2d749a5eebfecc48885c5991f05b4d'
CANONICAL = 'bc937f1f8fc912adfdd82f088ff129fdacbf962890b95c3e596f3c265b784e59'
PREPARED = '6650ef359b6450ce8887d599d67315831088104dc4ac9dc0de99cd162e18783b'
NATIVE = ('static void run_10b4b0(WorldState &s) {\n'
          '    halo2::native_tu15_weapon_target_admission::check(s);\n'
          + PARTITIONED_NATIVE_OWNER_END)


def install(canonical, output):
    entry = 'run_' + ENTRY
    original = function(canonical, entry)
    prepared = function(output, entry)
    if digest(original) != CANONICAL:
        raise ValueError('Canonical Sandbox TU1.5 target admission changed')
    require_selected_identity(canonical, original, {RESOLVER_PIN})
    if prepared == NATIVE and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if digest(prepared) != PREPARED or INCLUDE in output:
        raise ValueError('Prepared Sandbox TU1.5 target admission changed')
    return INCLUDE + output.replace(prepared, NATIVE, 1), [ENTRY]
