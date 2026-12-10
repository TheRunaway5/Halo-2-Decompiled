"""Bind the TU1.5 weapon clip resolver in its two live owner units."""

from hashlib import sha256
import re

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_clip_lookup.hpp"\n'
NAMESPACE = 'halo2::native_tu15_weapon_reload'
LIVE_PINS = {
    '16b31b': ('2a4eb98d5952b8a1bfa27ee9771615cc835ae135675134973ede5ce4a2b51439',
               'c6c82c0c95234c0f4c8b43939c1ff2c899b9cff4eeebc729e8218a4319efb079'),
    '1e3130': ('3760d9ea097b8fdd681aef7e36e9807a8689623390a3749df6916c894ec6ba96',
               '9e75d3372384fcef0afed681ec89f72dda8996034f10db505e8b77e5cd0bd37f'),
}
DEATH_PINS = {
    '16b31b': ('3f24178fb0b0a9fa908ea47d9c55d6281214f10dcc70674a6d51f5df79e64ef3',
               'ce15b31deb6ce21bbbde8168bb91e29feb032403db63c4eebe23a7ecb86d2100'),
}
DEATH_RESOLVER = 'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61'
CHILDREN = ('11e060', '1d3180', '1d3380', 'cfb40', '1d3d30', '1e3130', '1d40d0', '1d3350')


def function(source, entry):
    pattern = (rf'^static void run_{entry}\(WorldState &s\) \{{[\s\S]*?'
               r'^throw std::runtime_error\("Original solver fell outside authenticated CFG"\);\n\}')
    matches = re.findall(pattern, source, re.M)
    if len(matches) != 1:
        raise ValueError(f'Expected one complete TU1.5 clip lookup owner {entry}')
    return matches[0]


def install_entry(canonical, output, entry, *, live):
    raw_pin, prepared_pin = (LIVE_PINS if live else DEATH_PINS)[entry]
    original = function(canonical, entry)
    prepared = function(output, entry)
    if sha256(original.encode()).hexdigest() != raw_pin:
        raise ValueError(f'Canonical TU1.5 clip lookup owner {entry} changed')
    if not live:
        require_selected_identity(canonical, original, {DEATH_RESOLVER})
    opening = f'static void run_{entry}(WorldState &s) {{\n'
    if entry == '1e3130':
        body = f'    {NAMESPACE}::first_animation_resource(s);\n'
    elif live:
        children = ''.join(f'            case 0x{pc}u: run_{pc}(v); return;\n' for pc in CHILDREN)
        body = (f'    {NAMESPACE}::resolve_clip(s, [](WorldState &v, std::uint32_t target, std::uint32_t) {{\n'
                '        switch (target) {\n' + children
                + '            default: throw std::logic_error("Unavailable weapon clip lookup child");\n'
                '        }\n    });\n')
    else:
        body = (f'    {NAMESPACE}::resolve_clip(s, [](WorldState &v, std::uint32_t target, std::uint32_t site) {{\n'
                '        dispatch(v,target,site,false);\n    });\n')
    replacement = opening + body + PARTITIONED_NATIVE_OWNER_END
    if prepared == replacement:
        return output
    if sha256(prepared.encode()).hexdigest() != prepared_pin:
        raise ValueError(f'Prepared TU1.5 clip lookup owner {entry} changed')
    return output.replace(prepared, replacement, 1)


def install(canonical, output, *, live):
    pins = LIVE_PINS if live else DEATH_PINS
    for entry in pins:
        output = install_entry(canonical, output, entry, live=live)
    if INCLUDE not in output:
        output = INCLUDE + output
    return output, list(pins)
