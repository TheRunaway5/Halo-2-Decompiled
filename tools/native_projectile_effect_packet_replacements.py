"""Bind the TU1.5 impact effect scales and source packet."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_effect_iteration_replacements import bound as SESSION_GATE
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_effect_packet.hpp"\n'
DETAIL = 'halo2::native_projectile_effect_packet'
PHASES = {
    '100803': ('10083f', 'clamp_scales', ('100816', '100821', '100834'),
               'fe69750fbba11def175e6b4afd9e0a35e6e0425ef81898e883f9c57082ac2a35',
               'c27696dc2c03cbd15e0eff2aaa52f921b4ac92d5e9c0102ca7e50c375436249a'),
    '10083f': ('1008e2', 'needs_session_checks', ('10083f',),
               'a73066ca91dff153cdec6a258c3a69fb225e2dcdfd1acffec2056de7f139f341',
               '0ff43f141b7d7bb77e2490fb2d3f103e0bf3a2649748eb4a6905bd2ef7852033'),
}


def bound(entry, name):
    if entry == '10083f':
        return f'L{entry}:\n    if (!{DETAIL}::{name}(s)) goto L100902;\n'
    return f'    {DETAIL}::{name}(s);\n'


def span(entry, end, name):
    first = rf'[^\n]*instruction(?:_literal)?\(0x{entry}u\);[^\n]*\n'
    stop = rf'[^\n]*instruction(?:_literal)?\(0x{end}u\);'
    if end in PHASES:
        stop += '|' + re.escape(bound(end, PHASES[end][1]))
    elif end == '1008e2':
        stop += '|' + re.escape(SESSION_GATE(end, 'suppress_for_session'))
    return re.compile(r'^(?:' + first + '|' + re.escape(bound(entry, name)) +
                      r')[\s\S]*?(?=^(?:' + stop + '))', re.M)


def install(canonical, prepared):
    original = function(canonical, 'run_ffa60')
    owner = function(prepared, 'run_ffa60')
    result = owner
    installed = prepared.count(INCLUDE) == 1
    for entry, (end, name, labels, raw_pin, literal_pin) in PHASES.items():
        pattern = span(entry, end, name)
        raw, current = pattern.search(original), pattern.search(result)
        if not raw or not current or digest(raw[0]) != raw_pin:
            raise ValueError(f'Original projectile effect packet changed at {entry}')
        literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0])
        outside = original[:raw.start()] + original[raw.end():]
        incoming = (set(labels) - {entry}).intersection(re.findall(r'goto L([0-9a-f]+);', outside))
        if (digest(literal) != literal_pin or incoming or
                tuple(re.findall(r'^L([0-9a-f]+):', literal, re.M)) != labels):
            raise ValueError(f'Original projectile effect packet routing changed at {entry}')
        native = bound(entry, name)
        if installed and current[0] == native:
            continue
        if installed or current[0] != literal:
            raise ValueError(f'Unexpected prepared projectile effect packet at {entry}')
        result = result[:current.start()] + native + result[current.end():]
    if installed:
        return prepared, list(PHASES)
    if INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Expected one projectile effect packet owner')
    return INCLUDE + prepared.replace(owner, result, 1), list(PHASES)
