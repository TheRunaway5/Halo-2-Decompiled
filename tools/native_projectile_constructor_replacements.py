"""Bind the native TU1.5 projectile constructor and its two child owners."""

from hashlib import sha256

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_weapon_reload_replacements import function


INCLUDE = '#include "gameplay/objects/native_tu15_projectile_constructor.hpp"\n'
PINS = {
    'fd200': ('10abd0e3a02dd9dfdb1c5e1959eabde06ef22fe052157fe9bb77d5f2a91cdb14',
              '07a45b223fc48aab132f957d5b71b634e21d47b14e27b15bb8c61774d08a5f37',
              'initialize(s, run_1028b0, run_100d40, native_integer_multiply)'),
    '100d40': ('b49a99764bb826075cf4021b22fc5fb2966b1c776266c6e024ad9c9f403a2153',
               'f4622966ed69c62f9fa118e82e7a4bffd2c354aca2b8e07dc678ccdf8a22bdec',
               'angular_motion(s, native_fsin, native_fcos)'),
    '1028b0': ('fb1f64a2a814d2d155905495de9929d18d3135d5a5d36f1310d8c740d9180bce',
               '3d46c493d744c26e747597f0a38486158e9062ef760139a8af630f6ff5efe5aa',
               'damage_scale(s, [](WorldState &active) { dispatch(active, 0x1f1950u, 0x1028f4u, true); })'),
}


def install_entry(canonical, output, entry):
    raw_pin, prepared_pin, operation = PINS[entry]
    original = function(canonical, entry)
    prepared = function(output, entry)
    if sha256(original.encode()).hexdigest() != raw_pin:
        raise ValueError(f'Canonical TU1.5 projectile constructor owner {entry} changed')
    replacement = (
        f'static void run_{entry}(WorldState &s) {{\n'
        f'    halo2::native_tu15_projectile_constructor::{operation};\n'
        + PARTITIONED_NATIVE_OWNER_END
    )
    if prepared == replacement:
        return output
    if sha256(prepared.encode()).hexdigest() != prepared_pin:
        raise ValueError(f'Prepared TU1.5 projectile constructor owner {entry} changed')
    return output.replace(prepared, replacement, 1)


def install(canonical, output):
    for entry in PINS:
        output = install_entry(canonical, output, entry)
    if INCLUDE not in output:
        output = INCLUDE + output
    return output, list(PINS)
