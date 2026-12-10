"""Bind the original factory's retained body and placement publication."""

from hashlib import sha256

from native_weapon_reload_replacements import function


INCLUDE = '#include "gameplay/objects/native_tu15_factory_body_placement.hpp"\n'
RAW = '893c475ea2fdae2f79b3d7dfdb97a3b836bcce65fc8f25c95f47835ce096c30c'
PREPARED = '0620d99c2d4820765cc761253f6a3652b317316a8211e45be8a043ed32904f4e'
REPLACEMENT = (
    '    halo2::native_tu15_factory_body_placement::initialize_body(\n'
    '        s, run_c19d0, run_bbd50, run_c0f60, run_baba0);\n'
)


def section(text, opener):
    body = function(text, 'b9b70')
    end = 'Lb9f00:'
    if body.count(opener) != 1 or body.count(end) != 1:
        raise ValueError('Unexpected TU1.5 factory body publication boundary')
    return body[body.index(opener):body.index(end)]


def install(canonical, output):
    original = section(canonical, 'if(s.services.instruction){s.services.instruction(0xb9c1du);}')
    if sha256(original.encode()).hexdigest() != RAW:
        raise ValueError('Canonical TU1.5 factory body publication changed')
    if REPLACEMENT in output:
        return output
    prepared = section(output, 's.instruction_literal(0xb9c1du);')
    if sha256(prepared.encode()).hexdigest() != PREPARED:
        raise ValueError('Prepared TU1.5 factory body publication changed')
    if INCLUDE not in output:
        output = INCLUDE + output
    return output.replace(prepared, REPLACEMENT, 1)
