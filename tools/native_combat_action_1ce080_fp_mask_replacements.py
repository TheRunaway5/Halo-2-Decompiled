"""Bind the 1CE080 x87 and MXCSR exception-mask wrapper."""

import re

import native_combat_action_1864e0_contact_query_replacements as query
import native_combat_action_1864e0_mask_call_replacements as caller


ENTRY = '1ce080'
INCLUDE = '#include "physics/runtime/native_tu15_combat_action_1ce080_fp_mask.hpp"\n'
DETAIL = 'halo2::native_tu15_combat_action_1ce080_fp_mask'
SITES = ('1ce080', '1ce081', '1ce086', '1ce08b', '1ce090', '1ce095', '1ce099', '1ce09e',
         '1ce0a2', '1ce0a7', '1ce0aa')
DECLARATION = 'static void run_1ce080(WorldState &s) {\n'


def reference(canonical):
    owner = query.function(canonical, 'run_' + ENTRY)
    if query.digest(owner) != caller.CANONICAL_CHILD:
        raise ValueError('Canonical Combat Action 1CE080 mask wrapper changed')
    operands = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', query.function(canonical, 'selected')))
    if any(operands.get(word) != word for word in query.SELECTED.findall(owner)):
        raise ValueError('Combat Action 1CE080 TU1.5 operand selection changed')
    prepared = query.SELECTED.sub(r'\1', query.ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', owner))
    if query.digest(prepared) != caller.PREPARED_CHILD or tuple(query.CALLBACK.findall(prepared)) != SITES:
        raise ValueError('Prepared Combat Action 1CE080 mask wrapper changed')
    return prepared


def bind(prepared):
    return (DECLARATION
            + f'    if ({DETAIL}::enabled(s.image)) {{\n'
              f'        {DETAIL}::mask_exceptions(s, dispatch);\n'
              '        return;\n'
              '    }\n'
            + prepared.removeprefix(DECLARATION).replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,'))


def install(canonical, output):
    prepared = reference(canonical)
    bound = bind(prepared)
    owner = query.function(output, 'run_' + ENTRY)
    parent = query.function(output, 'run_' + query.OWNER)
    public = query.function(output, 'source_run_combat_action_tu15')
    if (output.count(owner) != 1 or parent.count(caller.BOUND) != 1
            or public.count('case 0x1ce080u:run_1ce080(s);break;') != 1):
        raise ValueError('Prepared Combat Action 1CE080 entry or direct caller changed')
    if owner == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if owner != prepared or INCLUDE in output:
        raise ValueError('Prepared Combat Action 1CE080 retained wrapper changed')
    return INCLUDE + output.replace(owner, bound, 1), [ENTRY]
