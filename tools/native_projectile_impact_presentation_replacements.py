"""Bind TU1.5 projectile impact requests and effect creation queries."""

import re

from native_model_marker_lookup_replacements import digest, function


ENTRY = '1027d0'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_impact_presentation.hpp"\n'
DETAIL = 'halo2::native_projectile_impact_presentation'
SPAN = re.compile(r'(?<=static void run_1027d0\(WorldState &s\) \{\n)[\s\S]*?(?=^\})', re.M)
RAW_PIN = '7a613c361b7b504efefb07e477d975ab5a37d4cdc9398b531769870b0c3b707b'
# The ordinary prepared pass groups the two original pop sequences before
# this owner binds. This pin covers that actual prepared body.
PREPARED_PIN = '3d6f44e5ff83edd98f66b52514cb9a3237bbb0b3ab68c4c9ced5bf693108170e'
BOUND = (f'    {DETAIL}::run(s, [&](WorldState &live) {{\n'
         '        dispatch(live, 0x18b1d0u, 0x102850u, false);\n'
         '    });\n')
NATIVE = 'static void run_1027d0(WorldState &s) {\n' + BOUND + '}\n'
MODE = '165b00'
MODE_PIN = 'a869884663f2ef672e7b46e1ab8e91760b53076b16765231b27fceca0851491f'
PREPARED_MODE_PIN = '4975bd4216a173452d79226d7dfeca386ca44195e52ea889a060786f894f38b8'
NATIVE_MODE = (f'static void run_{MODE}(WorldState &s) {{\n'
               f'    {DETAIL}::read_effect_mode(s);\n}}')
PROXIMITY = '1790a0'
PROXIMITY_INCLUDE = '#include "gameplay/weapons/native_tu15_effect_spawn_proximity.hpp"\n'
PROXIMITY_PIN = 'ca06691ea8297222ad340a970eb21448237eb519e49f6861868ba8e8a8813c7a'
PREPARED_PROXIMITY_PIN = '358f882be8a0db92e25ddfc417f197534f8a91191489f074d4fb1904e1440e98'
NATIVE_PROXIMITY = (f'static void run_{PROXIMITY}(WorldState &s) {{\n'
                    '    halo2::native_effect_spawn_proximity::run(s, [](WorldState &v) {run_172200(v);});\n}')


def bind_query(canonical, prepared, entry, native, raw_pin, prepared_pin):
    original = function(canonical, f'run_{entry}')
    owner = function(prepared, f'run_{entry}')
    if digest(original) != raw_pin or prepared.count(owner) != 1:
        raise ValueError(f'Original projectile effect query changed at {entry}')
    if owner == native:
        return prepared
    if digest(owner) != prepared_pin:
        raise ValueError(f'Unexpected prepared projectile effect query {entry} {digest(owner)}')
    return prepared.replace(owner, native, 1)


def install(canonical, prepared):
    original = function(canonical, 'run_1027d0')
    owner = function(prepared, 'run_1027d0')
    if digest(original) != RAW_PIN or prepared.count(owner) != 1:
        raise ValueError('Original projectile impact presentation changed')
    if owner != NATIVE.removesuffix('\n') or prepared.count(INCLUDE) != 1:
        if digest(owner) != PREPARED_PIN or INCLUDE in prepared:
            raise ValueError('Unexpected prepared projectile impact presentation')
        prepared = INCLUDE + prepared.replace(owner, NATIVE, 1)

    prepared = bind_query(canonical, prepared, MODE, NATIVE_MODE, MODE_PIN, PREPARED_MODE_PIN)
    prepared = bind_query(canonical, prepared, PROXIMITY, NATIVE_PROXIMITY, PROXIMITY_PIN, PREPARED_PROXIMITY_PIN)
    if PROXIMITY_INCLUDE not in prepared:
        prepared = PROXIMITY_INCLUDE + prepared
    return prepared, [ENTRY, MODE, PROXIMITY]
