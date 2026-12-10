"""Bind the observed TU1.5 LiveSupport first-person activity owner."""

from hashlib import sha256

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_weapon_reload_replacements import function


INCLUDE = '#include "gameplay/weapons/native_tu15_first_person_activity.hpp"\n'
RAW = '5a654b0754d3afe260d203b03ef19c9628864e634900940bc09b772504955633'
PREPARED = '10cf3d39ce5265f925b9e3733892a40749acf23046cc03257b2a6fcfcf45b3b7'
REPLACEMENT = (
    'static void run_16b736(WorldState &s) {\n'
    '    SourceFirstPersonActionObserverTu15::entry(s.memory,s.save(),s.services);\n'
    '    halo2::native_tu15_first_person_activity::request(s, run_169493,\n'
    '        [](WorldState &v) { v.required(0x16b78bu,0x16ad45u,false); },\n'
    '        [](WorldState &v) { v.required(0x16b7f5u,0x169863u,false); },\n'
    '        run_10acf0);\n'
    + PARTITIONED_NATIVE_OWNER_END
)


def install(canonical, output):
    original = function(canonical, '16b736')
    prepared = function(output, '16b736')
    if sha256(original.encode()).hexdigest() != RAW:
        raise ValueError('Canonical TU1.5 first-person activity owner changed')
    if prepared != REPLACEMENT:
        if sha256(prepared.encode()).hexdigest() != PREPARED:
            raise ValueError('Prepared TU1.5 first-person activity owner changed')
        output = output.replace(prepared, REPLACEMENT, 1)
    if INCLUDE not in output:
        output = INCLUDE + output
    return output, ['16b736']
