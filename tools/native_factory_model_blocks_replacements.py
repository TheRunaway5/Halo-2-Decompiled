"""Bind the factory's native model planning and suballocation phase."""

from hashlib import sha256

from native_weapon_reload_replacements import function


INCLUDE = '#include "gameplay/objects/native_tu15_factory_model_blocks.hpp"\n'
RAW = '336bc90ad0a4257afabb399eff62e7f90664d15ccce82a24a6f32ab614d3f62e'
PREPARED = '98afdfe035e9648d996e0ba74054da8aa0f679fe5d5909a60a88e6252c804d0e'
REPLACEMENT = (
    '    halo2::native_tu15_factory_model_blocks::install_blocks(\n'
    '        s, run_1d3180, run_1d3380, run_1d3350, run_be3b0, run_1cc4d0);\n'
)


def section(text):
    body = function(text, 'b9b70')
    begin, end = 'Lb9f00:', 'Lba0ef:'
    if body.count(begin) != 1 or body.count(end) != 1:
        raise ValueError('Unexpected TU1.5 factory model suballocation boundary')
    return body[body.index(begin):body.index(end)]


def install(canonical, output):
    original = section(canonical)
    if sha256(original.encode()).hexdigest() != RAW:
        raise ValueError('Canonical TU1.5 factory model suballocation changed')
    if REPLACEMENT in output:
        return output
    prepared = section(output)
    if sha256(prepared.encode()).hexdigest() != PREPARED:
        raise ValueError('Prepared TU1.5 factory model suballocation changed')
    if INCLUDE not in output:
        output = INCLUDE + output
    return output.replace(prepared, REPLACEMENT, 1)
