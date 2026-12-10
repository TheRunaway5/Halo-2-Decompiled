"""Bind the TU1.5 projectile direct-contact damage gates."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_direct_damage_gate.hpp"\n'
DETAIL = 'halo2::native_projectile_direct_damage_gate'
PHASES = {
    'ffc29': ('ffca0', 'skip_to_material',
              'd3332ee998e51c470d564e157e58ed95994a7aabc7c4bd4a71fe970f2f84320f',
              '06c2b338e6d02b38f84faec335a8c3986e830d62293d0d7e7d2fb6f9ab5383ac'),
    'ffca0': ('ffcc9', 'damage_mode',
              'b0dd4667f8fe2747fa77e9c767447e87112a2c0b834c16be532d5204444e4983',
              '5b53519ac7688d1d68ddcefffc634b1999332b0276cf4bdb5540bbb6fee8d649'),
}


def bound(entry, name):
    call = f'{DETAIL}::{name}(s)'
    if entry == 'ffc29':
        return f'L{entry}:\n    if ({call}) goto Lffe83;\n'
    return (f'L{entry}:\n    switch ({call}) {{\n'
            f'    case {DETAIL}::Mode::material: goto Lffe83;\n'
            f'    case {DETAIL}::Mode::direct_damage: goto Lffd65;\n'
            f'    case {DETAIL}::Mode::attached_session: break;\n'
            '    }\n')


def span(entry, end):
    stop = rf'[^\n]*instruction(?:_literal)?\(0x{end}u\);'
    if end in PHASES:
        stop += '|' + re.escape(bound(end, PHASES[end][1]))
    return re.compile(rf'^L{entry}:[\s\S]*?(?=^(?:{stop}))', re.M)


def install(canonical, prepared):
    original = function(canonical, 'run_ffa60')
    owner = function(prepared, 'run_ffa60')
    result = owner
    installed = prepared.count(INCLUDE) == 1
    for entry, (end, name, raw_pin, literal_pin) in PHASES.items():
        pattern = span(entry, end)
        raw, current = pattern.search(original), pattern.search(result)
        if not raw or not current or digest(raw[0]) != raw_pin:
            raise ValueError(f'Original projectile direct damage gate changed at {entry}')
        literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0])
        if digest(literal) != literal_pin or re.findall(r'^L([0-9a-f]+):', literal, re.M) != [entry]:
            raise ValueError(f'Original projectile direct damage gate routing changed at {entry}')
        native = bound(entry, name)
        if installed and current[0] == native:
            continue
        if installed or current[0] != literal:
            raise ValueError(f'Unexpected prepared projectile direct damage gate at {entry}')
        result = result[:current.start()] + native + result[current.end():]
    if installed:
        return prepared, list(PHASES)
    if INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Expected one projectile direct damage gate owner')
    return INCLUDE + prepared.replace(owner, result, 1), list(PHASES)
