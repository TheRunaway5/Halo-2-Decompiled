"""Bind TU1.5 impact session suppression and authored effect scanning."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_effect_iteration.hpp"\n'
DETAIL = 'halo2::native_projectile_effect_iteration'
PHASES = {
    '1008e2': ('100902', 'suppress_for_session',
               '45401ef38700f7bd69d268802ecd8824550b1526ae269c075716612b9482c29b',
               'b979cc3327d23ed1acb2358020c038b07c2fdfe2c589715c5b82be73304e61a6'),
    '100902': ('100922', 'begin_effects',
               'd5a6a772e3be12be097f8fb202569f510b32b6dee76ad048d1bbc8c9c9ec2ab8',
               'd9760f3c263c285495acff348a9730c19c0fcb8db6be63f232937830f7534465'),
    '100922': ('10092e', 'has_effect',
               '3358e1e346428b0159052dd3aeb25c2459cb080fae6fe5e633d49fbe090e00fa',
               '2ec5c3285b1ab8cffd15985b3889d0c252be145337fa1207a200c2cfbbfaacd4'),
    '100996': ('1009ab', 'advance_effect',
               'b5a507464d89d0553dd140899be4b56b42f912062332a0090e2b8a843a197bb2',
               '4e2c1ab216ccd4bc815659488693461e88e9f3ded8651ed9b12e36ebb32ab506'),
}


def bound(entry, name):
    call = f'{DETAIL}::{name}(s)'
    if entry == '1008e2':
        return f'    if ({call}) goto L100c21;\n'
    if entry == '100902':
        return f'L{entry}:\n    if (!{call}) goto L100b85;\n'
    if entry == '100922':
        return f'L{entry}:\n    if (!{call}) goto L100996;\n'
    return (f'L{entry}:\n    switch ({call}) {{\n'
            f'    case {DETAIL}::NextEffect::scan: goto L100922;\n'
            f'    case {DETAIL}::NextEffect::complete: goto L100a20;\n'
            f'    case {DETAIL}::NextEffect::secondary: break;\n'
            '    }\n')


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
    for entry, (end, name, raw_pin, literal_pin) in PHASES.items():
        pattern = span(entry, end, name)
        raw, current = pattern.search(original), pattern.search(result)
        if not raw or not current or digest(raw[0]) != raw_pin:
            raise ValueError(f'Original projectile effect iteration changed at {entry}')
        literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0])
        labels = [] if entry == '1008e2' else [entry]
        if digest(literal) != literal_pin or re.findall(r'^L([0-9a-f]+):', literal, re.M) != labels:
            raise ValueError(f'Original projectile effect iteration routing changed at {entry}')
        native = bound(entry, name)
        if installed and current[0] == native:
            continue
        if installed or current[0] != literal:
            raise ValueError(f'Unexpected prepared projectile effect iteration at {entry}')
        result = result[:current.start()] + native + result[current.end():]
    if installed:
        return prepared, list(PHASES)
    if INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Expected one projectile effect iteration owner')
    return INCLUDE + prepared.replace(owner, result, 1), list(PHASES)
