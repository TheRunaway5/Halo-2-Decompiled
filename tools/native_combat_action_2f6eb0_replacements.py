"""Bind the reverse transformed-body narrow-phase adapter in Combat Action."""

import re

from native_combat_action_1864e0_contact_query_replacements import (
    CALLBACK, ORIGINAL_CALLBACK, SELECTED, digest, function,
)


ENTRY = '2f6eb0'
INCLUDE = '#include "physics/runtime/native_tu15_combat_action_2f6eb0.hpp"\n'
DETAIL = 'halo2::native_tu15_combat_action_2f6eb0'
CANONICAL = '2ed5c94ad984edfb7d860584b6710e771a6362f099071d1f857ff2a2dc1c7d78'
PREPARED = 'ea815cdd4852d28350a9f25659245e33c08f9656fc0fe02fe011371804026b0f'
SIGNATURE = 'static void run_2f6eb0(WorldState &s) {\n'


def reference(canonical):
    owner = function(canonical, 'run_' + ENTRY)
    dispatcher = function(canonical, 'dispatch')
    caller = function(canonical, 'run_2f7130')
    public = function(canonical, 'source_run_combat_action_tu15')
    if (digest(owner) != CANONICAL or
            'if(target==selected(0x2f6eb0u,s.image)){run_2f6eb0(s);return;}' not in dispatcher or
            's.push(0x2f717au,selected(0x2f717fu,s.image));run_2f6eb0(s);' not in caller or
            'case 0x2f6eb0u:run_2f6eb0(s);break;' not in public):
        raise ValueError('Canonical Combat Action 2F6EB0 transform adapter or route changed')
    operands = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);',function(canonical,'selected')))
    if any(operands.get(value) != value for value in SELECTED.findall(owner)):
        raise ValueError('Combat Action 2F6EB0 TU1.5 operands changed')
    normalized = SELECTED.sub(r'\1',ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',owner))
    if digest(normalized) != PREPARED or len(CALLBACK.findall(normalized)) != 51:
        raise ValueError('Prepared Combat Action 2F6EB0 transform adapter changed')
    return normalized


def bound_stage(retained):
    if digest(retained) != PREPARED or not retained.startswith(SIGNATURE):
        raise ValueError('Prepared Combat Action 2F6EB0 retained body changed')
    retained = retained.removeprefix(SIGNATURE)
    retained = retained.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    retained = retained.replace('v(s.memory,', 'halo2::native_tu15_leaves::aligned_v(s.memory,')
    retained = retained.replace('vw(s.memory,', 'halo2::native_tu15_leaves::aligned_vw(s.memory,')
    retained = retained.replace('s.flags.shift(s.reg(6,4,0),0x5u,4)',
        'halo2::native_tu15_combat_action_1864e0_contact_query::shift_five<false>(s,s.reg(6,4,0))')
    return (SIGNATURE +
            f'    if ({DETAIL}::enabled(s.image)) {{\n'
            f'        {DETAIL}::run(s, dispatch);\n'
            '        return;\n'
            '    }\n'+retained)


def install(canonical, output):
    retained = reference(canonical)
    owner = function(output, 'run_' + ENTRY)
    if output.count(owner) != 1:
        raise ValueError('Prepared Combat Action 2F6EB0 has multiple owners')
    bound = bound_stage(retained)
    if owner == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if owner != retained or INCLUDE in output:
        raise ValueError('Prepared Combat Action 2F6EB0 transform adapter changed')
    return INCLUDE + output.replace(owner,bound,1), [ENTRY]
