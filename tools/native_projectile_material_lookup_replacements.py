"""Bind the authenticated TU1.5 live projectile material lookup."""

from hashlib import sha256

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import function


ENTRY = '1024c0'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_material_lookup.hpp"\n'
CANONICAL = '87646db59b5f2639a0d04d10ab028369a674b384c5891255ff193d16e80ec52b'
PREPARED = (
    '9a78850ebe65ba7afc8a9ff040093f76f2811635a72b6450fc7d074012812c9d',
    # Existing prepared epilogues group the adjacent register pops.
    '9605a6ae81e09db9730c8302a516669fd8d067c250a0ed8a7f8a3cd01e3d6811',
)
NATIVE = ('static void run_1024c0(WorldState &s) {\n'
          '    halo2::native_projectile_material_lookup_tu15::lookup(s);\n'
          + PARTITIONED_NATIVE_OWNER_END)


def install(canonical, output):
    original = function(canonical, 'run_' + ENTRY)
    if sha256(original.encode()).hexdigest() != CANONICAL:
        raise ValueError('Canonical projectile material lookup changed')
    if output.count(INCLUDE) == 1 and output.count(NATIVE) == 1:
        return output, [ENTRY]
    prepared = function(output, 'run_' + ENTRY)
    if INCLUDE in output or sha256(prepared.encode()).hexdigest() not in PREPARED:
        raise ValueError('Prepared projectile material lookup changed')
    return INCLUDE + output.replace(prepared, NATIVE, 1), [ENTRY]
