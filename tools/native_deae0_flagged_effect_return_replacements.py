"""Bind the TU1.5 DEAE0 flagged effect call at DEF88 and its original RET 8."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'def71'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_flagged_effect_return.hpp"\n'
DETAIL = 'halo2::native_deae0_flagged_effect_return'
SPAN = re.compile(r'^Ldef71:[\s\S]*?(?=^Ldef9a:)', re.M)
ORIGINAL = 'd39613fddb85e4027ba05768f290636c78eee623b20d00f193b5d9eb099b7cd8'
PREPARED = '3596082054495f48d4b41981dbe4621b1d445d3c05977ec4ad1bfc1d588df6a8'
GROUP = 'if(!s.try_pop_registers<7,6,5,3>(0xdef90u)){'
SITES = ('def71', 'def77', 'def7e', 'def80', 'def83', 'def84', 'def86', 'def88',
         'def8d', 'def8e', 'def8f', 'def90', 'def91', 'def97')
RESUMES = ('def77', 'def7e', 'def84', 'def86', 'def8d', 'def8e', 'def8f', 'def90', 'def91')
BEGIN_NATIVE = f'    switch ({DETAIL}::run(s,'


def bound_stage(reference):
    call = 'target=0x1eea50u;s.push(0xdef88u,0xdef8du);dispatch(s,target,0xdef88u,false);'
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES or
            reference.count(GROUP) != 1 or reference.count(call) != 1 or
            not reference.endswith('s.pop();s.gp[4]+=8u;return;\n')):
        raise ValueError('Prepared DEF71 flagged effect return changed')
    body = reference.removeprefix('Ldef71: ').replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    routes = []
    for pc in RESUMES:
        marker = GROUP if pc == 'def8d' else f's.instruction_literal(0x{pc}u);'
        label = f'L_deae0_flagged_effect_return_resume_{pc}'
        if body.count(marker) != 1:
            raise ValueError(f'Original DEF71 flagged effect return resume changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return ('Ldef71:\n' + BEGIN_NATIVE + '[&](auto target,auto site,bool tail) {\n'
            + '        dispatch(s,target,site,tail);\n'
            + '    })) {\n'
            + '    case 0: break;\n'
            + f'    case {DETAIL}::returned: return;\n'
            + ''.join(routes)
            + '    default: throw std::logic_error("Unexpected DEF71 flagged effect return continuation");\n'
            + '    }\n' + body)


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    original = function(canonical, 'run_deae0')
    owner = function(prepared, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if (not phase or not current or digest(phase[0]) != ORIGINAL or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{pc}:') != 1 for pc in (ENTRY, 'def9a'))):
        raise ValueError('Canonical DEF71 flagged effect owner changed')
    outside = original[:phase.start()] + original[phase.end():]
    if outside.count('goto Ldef71;') != 1 or 'case 0xdef71u:goto Ldef71;' not in outside:
        raise ValueError('Canonical DEF71 flagged effect table ingress changed')
    if BEGIN_NATIVE in current[0]:
        from specialize_native_operands import group_literal_stack_pops
        reference, groups = group_literal_stack_pops(ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0]))
        if groups == 1 and current[0] == bound_stage(reference) and prepared.count(INCLUDE) == 1:
            return prepared, [ENTRY]
        raise ValueError('Unexpected bound DEF71 flagged effect return')
    if INCLUDE in prepared:
        raise ValueError('Unexpected DEF71 flagged effect include')
    body = owner[:current.start()] + bound_stage(current[0]) + owner[current.end():]
    return INCLUDE + prepared.replace(owner, body, 1), [ENTRY]
