"""Bind native TU1.5 object factory placement in live support."""

from hashlib import sha256

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_weapon_reload_replacements import function


INCLUDE = '#include "gameplay/objects/native_tu15_factory_placement.hpp"\n'
PINS = {
    '10dc30': ('a0e5556a08503c0e762a9d53ed0a2eebc3d20c62d5b73001fd7c1633e14519be',
               'b803bbab8ccee14ed4350a40c8708c4a858aa0e68db577027400c39f231498ce',
               'place_object'),
    'c1540': ('bf3524773ea30b0dded97560bc112bfb8ae99cfdebb924a979e889575bec5764',
              'ae7f363cfe6b1fe6b4c40f5d300e7bf9b0bb954c36e76503a95fc3649d9136e8',
              'locate_object'),
}


def install_entry(canonical, output, entry):
    raw_pin, prepared_pin, operation = PINS[entry]
    original = function(canonical, entry)
    prepared = function(output, entry)
    if sha256(original.encode()).hexdigest() != raw_pin:
        raise ValueError(f'Canonical TU1.5 factory placement owner {entry} changed')
    direct = ''
    if entry == 'c1540':
        direct = (
            '            switch (target) {\n'
            '                case 0x11e600u: run_11e600(active); return;\n'
            '                case 0x1e60c0u: run_1e60c0(active); return;\n'
            '                case 0x11e5c0u: run_11e5c0(active); return;\n'
            '            }\n'
        )
    replacement = (
        f'static void run_{entry}(WorldState &s) {{\n'
        f'    halo2::native_tu15_factory_placement::{operation}(\n'
        '        s, [](WorldState &active, std::uint32_t target, std::uint32_t site) {\n'
        + direct
        + '            dispatch(active, target, site, false);\n'
        '        });\n'
        + PARTITIONED_NATIVE_OWNER_END
    )
    if prepared == replacement:
        return output
    if sha256(prepared.encode()).hexdigest() != prepared_pin:
        raise ValueError(f'Prepared TU1.5 factory placement owner {entry} changed')
    return output.replace(prepared, replacement, 1)


def install(canonical, output):
    for entry in PINS:
        output = install_entry(canonical, output, entry)
    if INCLUDE not in output:
        output = INCLUDE + output
    return output, list(PINS)
