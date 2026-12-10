"""Bind the indexed contact-agent call and preserve its resolved dispatch."""

import re

import native_combat_action_1864e0_contact_query_replacements as query
import native_combat_action_1864e0_contact_selection_replacements as select
import native_combat_action_1864e0_shape_dispatch_replacements as shape


ENTRY = '186636'
INCLUDE = '#include "physics/runtime/native_tu15_combat_action_1864e0_agent_call.hpp"\n'
DETAIL = 'halo2::native_tu15_combat_action_1864e0_agent_call'
RETAINED = select.CALLER.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
BOUND = (f'{shape.NARROWPHASE}:\n'
         f'    if ({DETAIL}::enabled(s.image)) {{\n'
         f'        {DETAIL}::run(s, dispatch);\n'
         f'        goto {select.INGRESS};\n'
         '    }\n' + RETAINED)


def install(canonical, output):
    raw = query.function(canonical, 'run_' + query.OWNER)
    owner = query.function(output, 'run_' + query.OWNER)
    match = re.search(r'^if\(s\.services\.instruction\)\{s\.services\.instruction\(0x186636u\);\}.*\n', raw, re.M)
    operands = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', query.function(canonical, 'selected')))
    if (query.digest(raw) != query.CANONICAL or not match or
            any(operands.get(word) != word for word in query.SELECTED.findall(match[0]))):
        raise ValueError('Canonical Combat Action 186636 dispatch changed')
    selected = query.SELECTED.sub(r'\1',query.ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',match[0]))
    if selected != select.CALLER:
        raise ValueError('Prepared Combat Action 186636 dispatch operands changed')
    prepared_exit = select.bound_stage(select.reference(canonical))
    if output.count(owner) != 1 or owner.count(prepared_exit) != 1:
        raise ValueError('Combat Action 186636 contact scan continuation changed')
    if owner.count('\n' + BOUND + prepared_exit) == 1 and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    stage = '\n' + shape.NARROWPHASE + ': ' + select.CALLER + prepared_exit
    if owner.count(stage) != 1 or INCLUDE in output:
        raise ValueError('Prepared Combat Action 186636 dynamic call shape changed')
    result = owner.replace(stage,'\n' + BOUND + prepared_exit,1)
    return INCLUDE + output.replace(owner,result,1), [ENTRY]
