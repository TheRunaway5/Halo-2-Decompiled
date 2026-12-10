"""Bind TU1.5 projectile follow-up and terminal effect requests."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_follow_up_effects.hpp"\n'
DETAIL = 'halo2::native_projectile_follow_up_effects'
PHASES = {
    '100a20': ('100a30', 'reset_index', ('100a20',),
               '360e5c5bcb709d3088ae83ab94954fc612f02a2c97b97b214600ceb69030944f',
               'b3481e9f11fc63754e0f1103f07d5b778b8704fd6592c8c9ce5ba139fd08bd61'),
    '100a30': ('100a40', 'has_effect', ('100a30',),
               'a12667567497d78f226de34158882291cdbf93d7dd1673147e5887dd64b1b1d7',
               '95111faa754ba8f8ff0e92b83c60d778b0020f4c94412c22f0f8607d11f15d2b'),
    '100b25': ('100b64', 'next_effect', ('100b25', '100b3b'),
               '6b4527f4de3edcc2df3475afd19cc81ff0cafc1ff933d7e6ff90e6a3f6763ec3',
               'e69373c07f675b8553181c5a819535fbe783c1a95dc8d48e89a1b5eeb98fdb24'),
    '100b64': ('100b80', 'prepare_secondary_call', ('100b64',),
               '331e44c2216cc84e7d7267cbaaeb7bacefbb398e648f1146617ab45bde85c7a4',
               '49e755cc19fb3851007f2a49c4a78f058d434521f267ae6bd9c97795043e2a07'),
    '100b85': ('100bac', 'needs_terminal_effect', ('100b85',),
               '7ba143d00fa57fab378d1d53ee41bf213eb9bb1b9dfb94be8d5a2b7da525e7da',
               'dea664fd0d1abf8520bf0141f8baaca0468877bc53a002b7fa63e1d913786c5f'),
    '100bac': ('100c1c', 'prepare_terminal_effect', ('100bac', '100c17'),
               '471ed08491200a00f54a48940a1f47165f7daa2fb737aed0e163c12ec4dcf572',
               'ff3b3d441e03c47a13e5a79615355bf682ec0215181a41ebc28bd331c34ebd06'),
}


def bound(entry, name):
    call = f'{DETAIL}::{name}(s)'
    if entry == '100b25':
        return (f'L{entry}:\n    switch ({call}) {{\n'
                f'    case {DETAIL}::Next::scan: goto L100a30;\n'
                f'    case {DETAIL}::Next::complete: goto L100b85;\n'
                f'    case {DETAIL}::Next::emit: break;\n'
                '    }\n')
    branch = {'100a30': '100b25', '100b85': '100c21'}.get(entry)
    statement = f'if (!{call}) goto L{branch};' if branch else f'{call};'
    return f'L{entry}:\n    {statement}\n'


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
    for entry, (end, name, labels, raw_pin, literal_pin) in PHASES.items():
        pattern = span(entry, end)
        raw, current = pattern.search(original), pattern.search(result)
        if not raw or not current or digest(raw[0]) != raw_pin:
            raise ValueError(f'Original projectile follow-up effect changed at {entry}')
        literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0])
        outside = original[:raw.start()] + original[raw.end():]
        incoming = (set(labels) - {entry}).intersection(re.findall(r'goto L([0-9a-f]+);', outside))
        if (digest(literal) != literal_pin or incoming or
                tuple(re.findall(r'^L([0-9a-f]+):', literal, re.M)) != labels):
            raise ValueError(f'Original projectile follow-up effect routing changed at {entry}')
        native = bound(entry, name)
        if installed and current[0] == native:
            continue
        if installed or current[0] != literal:
            raise ValueError(f'Unexpected prepared projectile follow-up effect at {entry}')
        result = result[:current.start()] + native + result[current.end():]
    if installed:
        return prepared, list(PHASES)
    if INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Expected one projectile follow-up effect owner')
    return INCLUDE + prepared.replace(owner, result, 1), list(PHASES)
