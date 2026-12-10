"""Bind the TU1.5 post-response event gate and collision point publication."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_response_handoff.hpp"\n'
DETAIL = 'halo2::native_projectile_response_handoff'
PHASES = {
    '100192': ('1001bd', '1002c1', 'needs_secondary_event', ('100192', '1001b3'),
               '796d63ee3cf5641510c5780de24b2b7aa356c8cf76de10fd51f399378fda377f',
               'b255143d1874ff644015a5e2e45da2bd24adfc4780c6ed71f52cdc4f1ea854a1'),
    '1002c1': ('1002eb', '100406', 'publish_hit_point', ('1002c1',),
               '6354555c1b6b756160b02f1dd5d5f84c66029699ce9dbf47dfc8181d2ebbf9ec',
               '6e8da7e87455bed7c2228734682045ff4964e6365530883fd3cc3d059f197091'),
}


def span(entry, end):
    return re.compile(rf'^L{entry}:[\s\S]*?(?=^[^\n]*instruction(?:_literal)?\(0x{end}u\);)', re.M)


def install(canonical, prepared):
    original = function(canonical, 'run_ffa60')
    owner = function(prepared, 'run_ffa60')
    result = owner
    installed = prepared.count(INCLUDE) == 1
    for entry, (end, alternate, name, labels, raw_pin, literal_pin) in PHASES.items():
        pattern = span(entry, end)
        raw, current = pattern.search(original), pattern.search(result)
        if not raw or not current or digest(raw[0]) != raw_pin:
            raise ValueError(f'Original projectile response handoff changed at {entry}')
        literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0])
        outside = original[:raw.start()] + original[raw.end():]
        incoming = set(labels[1:]).intersection(re.findall(r'goto L([0-9a-f]+);', outside))
        if (digest(literal) != literal_pin or incoming or
                tuple(re.findall(r'^L([0-9a-f]+):', literal, re.M)) != labels):
            raise ValueError(f'Original projectile response handoff routing changed at {entry}')
        native = f'L{entry}:\n    if (!{DETAIL}::{name}(s)) goto L{alternate};\n'
        if installed and current[0] == native:
            continue
        if installed or current[0] != literal:
            raise ValueError(f'Unexpected prepared projectile response handoff at {entry}')
        result = result[:current.start()] + native + result[current.end():]
    if installed:
        return prepared, list(PHASES)
    if INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Expected one projectile response handoff owner')
    return INCLUDE + prepared.replace(owner, result, 1), list(PHASES)
