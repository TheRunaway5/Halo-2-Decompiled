"""Bind the TU1.5 in-place contact direction normalize-or-default owner."""

import re

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import digest, function


ENTRY = '122b60'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_direction_basis.hpp"\n'
DETAIL = 'halo2::native_projectile_direction_basis'
SPAN = re.compile(r'(?<=static void run_122b60\(WorldState &s\) \{\n)[\s\S]*?(?=^\})', re.M)
RAW_PIN = 'aa7adee79b4690dec375a14b868657ef0e08e081be3a4114b240eca32019ea1f'
PREPARED_PIN = '82328a04071a82350a131a0dcf4f9e04e726b328d12b0b6f75039027c8dfbe5a'
CALL = f'    {DETAIL}::normalize_or_default(s);\n'
NATIVE = 'static void run_122b60(WorldState &s) {\n' + CALL + PARTITIONED_NATIVE_OWNER_END


def install(canonical, prepared):
    original = function(canonical, 'run_122b60')
    owner = function(prepared, 'run_122b60')
    if digest(original) != RAW_PIN or prepared.count(owner) != 1:
        raise ValueError('Original projectile direction basis changed')
    if owner == NATIVE and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if digest(owner) != PREPARED_PIN or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile direction basis')
    return INCLUDE + prepared.replace(owner, NATIVE, 1), [ENTRY]
