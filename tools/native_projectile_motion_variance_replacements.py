"""Bind the TU1.5 projectile motion-variance gates and rotation call."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_motion_variance.hpp"\n'
DETAIL = 'halo2::native_projectile_motion_variance'
PHASES = {
    '10050b': ('100533', 'rotate_if_needed',
               '7f0738597ad5450c9d8f9c1e6c27ddef0d8db9883b619a99409ac04e6203eb23',
               '267687b8cdd6b78487bc7724bdd0badad2a19864626f81fe5e2e1e700f0270c4'),
    '100533': ('100549', 'needs_speed_variance',
               '7f9e383efc2ad279b1ded69a0661f507a1b46c25d4e4b52c0512773088e21182',
               '65da9f5baa3efe825f531b82cb4369226c71dce0f10966eb2aedd238f587be80'),
    '1006af': ('1006cc', 'reset_unhandled_response',
               '6ad30c9014651bc3fc33c3644af4d95a6badd60b3f06074c780fc9b1b83a85e2',
               'bac3f6a2bfd911d3e1993036238b4e95d0a600ecf3366634833992d77131d633'),
}


def bound(entry):
    if entry == '10050b':
        return (f'L{entry}:\n    {DETAIL}::rotate_if_needed(s, [](WorldState &live) {{\n'
                '        run_148e20(live);\n'
                '    });\n')
    if entry == '100533':
        return f'L{entry}:\n    if (!{DETAIL}::needs_speed_variance(s)) goto L1005c9;\n'
    return f'L{entry}:\n    {DETAIL}::reset_unhandled_response(s);\n    goto L10050b;\n'


def span(entry, end):
    stop = rf'[^\n]*instruction(?:_literal)?\(0x{end}u\);'
    if end in PHASES:
        stop += '|' + re.escape(bound(end))
    return re.compile(rf'^L{entry}:[\s\S]*?(?=^(?:{stop}))', re.M)


def install(canonical, prepared):
    original = function(canonical, 'run_ffa60')
    owner = function(prepared, 'run_ffa60')
    result = owner
    installed = prepared.count(INCLUDE) == 1
    for entry, (end, _, raw_pin, literal_pin) in PHASES.items():
        pattern = span(entry, end)
        raw, current = pattern.search(original), pattern.search(result)
        if not raw or not current or digest(raw[0]) != raw_pin:
            raise ValueError(f'Original projectile motion variance changed at {entry}')
        literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0])
        if digest(literal) != literal_pin or re.findall(r'^L([0-9a-f]+):', literal, re.M) != [entry]:
            raise ValueError(f'Original projectile motion variance routing changed at {entry}')
        native = bound(entry)
        if installed and current[0] == native:
            continue
        if installed or current[0] != literal:
            raise ValueError(f'Unexpected prepared projectile motion variance at {entry}')
        result = result[:current.start()] + native + result[current.end():]
    if installed:
        return prepared, list(PHASES)
    if INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Expected one projectile motion variance owner')
    return INCLUDE + prepared.replace(owner, result, 1), list(PHASES)
