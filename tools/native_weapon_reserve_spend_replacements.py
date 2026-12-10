"""Bind the complete TU1.5 Sandbox weapon reserve debit owner."""

from hashlib import sha256

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_selected_operand_binding import require_selected_identity
from native_weapon_reload_replacements import function


ENTRY = '105c50'
RAW_PIN = 'fc10dd65185d2465caa8782f728ac2bf808c9ae181018ea0f12d8b446d2401aa'
PREPARED_PIN = 'ca674c6ca1e5aa1af69ee5f833f985a09a17f1dfc44a5a9846aa5363cbc36d69'
RESOLVER_PIN = '0fddb23fd6f15344aa915c1c50b845847dd34460782d49467474e9e1cfed5fed'
INCLUDE = '#include "gameplay/weapons/native_tu15_weapon_reserve_spend.hpp"\n'


def install(canonical, output):
    original = function(canonical, ENTRY)
    prepared = function(output, ENTRY)
    if sha256(original.encode()).hexdigest() != RAW_PIN:
        raise ValueError('Canonical TU1.5 weapon reserve spend owner changed')
    require_selected_identity(canonical, original, {RESOLVER_PIN})
    replacement = (
        'static void run_105c50(WorldState &s) {\n'
        '    halo2::native_tu15_weapon_reload::spend_reserve(\n'
        '        s, [](WorldState &active, std::uint32_t target, std::uint32_t site) {\n'
        '            dispatch(active, target, site, false);\n'
        '        });\n'
        + PARTITIONED_NATIVE_OWNER_END
    )
    if prepared != replacement:
        if sha256(prepared.encode()).hexdigest() != PREPARED_PIN:
            raise ValueError('Prepared TU1.5 weapon reserve spend owner changed')
        output = output.replace(prepared, replacement, 1)
    if INCLUDE not in output:
        output = INCLUDE + output
    return output, [ENTRY]
