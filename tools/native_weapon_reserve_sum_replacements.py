"""Bind the full TU1.5 reserve query in live support."""

from hashlib import sha256

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_weapon_reload_replacements import function


INCLUDE = '#include "gameplay/units/native_tu15_seat_sum.hpp"\n'
ENTRY = '1059c0'
RAW_PIN = 'ebcdd0f82a820fcb30300076aa5d6ecd801b3020ba35e47381036c7dbafaf58f'
PREPARED_PINS = {
    '0ee828850c2fdbf946d5f055588627e7e2e8d782bc74a295ab5524d8f9cc6d76',
    # Archived replay cohort with its earlier reference comparison prefix.
    'e4054f648fc2470cd41de0a7d51c86585da90b915af2cb8982ed9b1384e35bfb',
}


def install(canonical, output):
    original = function(canonical, ENTRY)
    prepared = function(output, ENTRY)
    if sha256(original.encode()).hexdigest() != RAW_PIN:
        raise ValueError('Canonical TU1.5 weapon reserve sum owner changed')
    replacement = (
        'static void run_1059c0(WorldState &s) {\n'
        '    halo2::native_seat_sum_detail::live(s, [](auto &active) { run_10b0f0(active); });\n'
        + PARTITIONED_NATIVE_OWNER_END
    )
    if prepared != replacement:
        if sha256(prepared.encode()).hexdigest() not in PREPARED_PINS:
            raise ValueError('Prepared TU1.5 weapon reserve sum owner changed')
        output = output.replace(prepared, replacement, 1)
    if INCLUDE not in output:
        output = INCLUDE + output
    return output, [ENTRY]
