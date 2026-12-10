"""Bind the TU1.5 DEAE0 final effect publication and return."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df542'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_publish_return.hpp"\n'
DETAIL = 'halo2::native_deae0_publish_return'
SPAN = re.compile(r'^Ldf542:[\s\S]*?(?=^Ldf571:)', re.M)
ORIGINAL = 'cb21d862296cab474ad369bad5f295ed65bb2e98c39811c4eecc4575ccb24987'
PREPARED = '9c5e5040c609a102346a798dd058cdac0c88c216ae47ee5fbb632d0ba71abb94'
SITES = ('df542', 'df546', 'df54d', 'df553', 'df55a', 'df55b', 'df55f',
         'df564', 'df565', 'df566', 'df567', 'df568', 'df56e')


def bound_stage(reference):
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES or
            reference.count('target=0x1eeb00u;s.push(0xdf55fu,0xdf564u);dispatch(s,target,0xdf55fu,false);') != 1):
        raise ValueError('Prepared DF542 effect publication changed')
    return ('Ldf542:\n'
            f'    if ({DETAIL}::run(s, [&](auto target, auto site, bool tail) {{\n'
            '        dispatch(s,target,site,tail);\n'
            '    })) return;\n'
            + reference.removeprefix('Ldf542: ').replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,'))


def prepare(original):
    from specialize_native_operands import group_literal_stack_pops

    literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original)
    prepared, groups = group_literal_stack_pops(literal)
    if groups != 1 or digest(prepared) != PREPARED:
        raise ValueError('DF542 prepared stack-pop group changed')
    return prepared


def install(canonical, output):
    raw = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != ORIGINAL or
            raw.count('goto Ldf542;') != 2 or output.count(owner) != 1):
        raise ValueError('Canonical DF542 effect publication changed')
    reference = prepare(original[0])
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output:
        raise ValueError('Prepared DF542 effect publication continuation changed')
    rewritten = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, rewritten, 1), [ENTRY]
