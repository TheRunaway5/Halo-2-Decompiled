"""Bind the TU1.5 incident direction and impact effect basis/transform requests."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_effect_frame.hpp"\n'
DETAIL = 'halo2::native_projectile_effect_frame'
PHASES = {
    '100756': ('100798', 'prepare_incident_direction', ('100756',),
               '228d361fbcd9b300b338dd905d97b4c73e5f0b121027abc5e23c60a6219fc2d3',
               'fc86220492d9e39f9b9c7f62ee2a7e18a874beb70ba11768bb635ef82ddf2283'),
    '100798': ('1007e7', 'prepare_basis_request', ('100798','1007d1','1007d8','1007dd'),
               '1594361e9be8b1ded5e5bd9f258ec8df0c6c0e827e54c2f2aa69143d7df540fa',
               '5ce09ff216ff8abc189ef5f22d1eee74f77fdffdf8bd7fce8979d36217efe5c7'),
    '1007ec': ('1007fe', 'prepare_transform', (),
               'e7b63c729094db74a8bc1e0099e4004a2421262a227e9787b56c1546ff7f12b7',
               '758472059e86297fd1c24f7d13b962837ff11ee1890122a68d89b6f93823eeab'),
}


def bound(entry, name):
    label = '' if entry == '1007ec' else f'L{entry}:\n'
    return f'{label}    {DETAIL}::{name}(s);\n'


def span(entry, end, name):
    first = rf'[^\n]*instruction(?:_literal)?\(0x{entry}u\);[^\n]*\n'
    stop = rf'[^\n]*instruction(?:_literal)?\(0x{end}u\);'
    if end in PHASES:
        stop += '|' + re.escape(bound(end, PHASES[end][1]))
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
            raise ValueError(f'Original projectile effect frame changed at {entry}')
        literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0])
        outside = original[:raw.start()] + original[raw.end():]
        incoming = (set(labels) - {entry}).intersection(re.findall(r'goto L([0-9a-f]+);', outside))
        if (digest(literal) != literal_pin or incoming or
                tuple(re.findall(r'^L([0-9a-f]+):', literal, re.M)) != labels):
            raise ValueError(f'Original projectile effect frame routing changed at {entry}')
        native = bound(entry, name)
        if installed and current[0] == native:
            continue
        if installed or current[0] != literal:
            raise ValueError(f'Unexpected prepared projectile effect frame at {entry}')
        result = result[:current.start()] + native + result[current.end():]
    if installed:
        return prepared, list(PHASES)
    if INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Expected one projectile effect frame owner')
    return INCLUDE + prepared.replace(owner, result, 1), list(PHASES)
