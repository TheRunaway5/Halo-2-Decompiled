"""Bind the TU1.5 projectile contact effect-transform owner."""

import re

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import digest, function


ENTRY = '179230'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_transform.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_transform'
SPAN = re.compile(r'(?<=static void run_179230\(WorldState &s\) \{\n)[\s\S]*?(?=^\})', re.M)
RAW_PIN = '63e5369622dfc28b2dbd90884752114cf925ebb2c4dee063bf6b38738b724465'
PREPARED_PIN = '642f14582936e76432abc7b097e9061c8fcf576d2a434d02c0416e59d361d108'
CALL = f'    {DETAIL}::build(s);\n'
NATIVE = 'static void run_179230(WorldState &s) {\n' + CALL + PARTITIONED_NATIVE_OWNER_END


def install(canonical, prepared):
    original = function(canonical, 'run_179230')
    owner = function(prepared, 'run_179230')
    if digest(original) != RAW_PIN or prepared.count(owner) != 1:
        raise ValueError('Original projectile contact transform changed')
    if owner == NATIVE and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if digest(owner) != PREPARED_PIN or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile contact transform')
    return INCLUDE + prepared.replace(owner, NATIVE, 1), [ENTRY]
