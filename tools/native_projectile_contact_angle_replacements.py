"""Bind the source vector-angle owner used in TU1.5 projectile contacts."""

import re

from native_model_marker_lookup_replacements import digest, function


ENTRY = '11f7e0'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_angle.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_angle'
SPAN = re.compile(r'(?<=static void run_11f7e0\(WorldState &s\) \{\n)[\s\S]*?(?=^\})', re.M)
RAW_PIN = 'a16e439f889b541c3742ab826181c532c363ad12ced8efc870464e30d3ec4d61'
PREPARED_PIN = '3893859b978227ea9bc3fa61d38e6144f205c354085a7596592f7a20b5f3dc25'
BOUND = (f'    {DETAIL}::between(s, [](WorldState &live) {{\n'
         '        run_32ccd8(live);\n'
         '    });\n')
NATIVE = 'static void run_11f7e0(WorldState &s) {\n' + BOUND + '}\n'


def install(canonical, prepared):
    original = function(canonical, 'run_11f7e0')
    owner = function(prepared, 'run_11f7e0')
    if digest(original) != RAW_PIN or prepared.count(owner) != 1:
        raise ValueError('Original projectile contact angle changed')
    if owner == NATIVE.removesuffix('\n') and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if digest(owner) != PREPARED_PIN or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile contact angle')
    return INCLUDE + prepared.replace(owner, NATIVE, 1), [ENTRY]
