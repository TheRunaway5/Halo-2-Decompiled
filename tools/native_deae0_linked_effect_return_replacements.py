"""Bind the TU1.5 DEAE0 effect call at DEF41 and its original RET 8."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK


ENTRY = 'def41'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_linked_effect_return.hpp"\n'
DETAIL = 'halo2::native_deae0_linked_effect_return'
SPAN = re.compile(r'^Ldef41:[\s\S]*?(?=^Ldef71:)', re.M)
ORIGINAL = '402537935b4d4fe8d64b95cebc3851350d4da2d70c19c9c45d18462b54d46ec5'
PREPARED = 'f7d5a2bfb2276997d23367fa339036c381efb493c0b6def127e9a9aaca1a1cae'
GROUP = 'if(!s.try_pop_registers<7,6,5,3>(0xdef67u)){'
RESUMES = ('def47','def4e','def55','def5d','def5e','def5f','def64',
           'def65','def66','def67','def68','def6e')


def bound_stage(reference):
    sites = CALLBACK.findall(reference)
    if (digest(reference) != PREPARED or sites != [ENTRY,*RESUMES] or reference.count(GROUP) != 1 or
            reference.count('target=0x1ee610u;s.push(0xdef5fu,0xdef64u);dispatch(s,target,0xdef5fu,false);') != 1
            or not reference.endswith('s.pop();s.gp[4]+=8u;return;\n')):
        raise ValueError('Prepared DEF41 effect-return sequence changed')
    body = reference.removeprefix('Ldef41: ').replace('s.push(','halo2::native_two_bone_solve::push_word(s,')
    routes = []
    for pc in RESUMES:
        marker = GROUP if pc == 'def64' else f's.instruction_literal(0x{pc}u);'
        label = f'L_deae0_linked_effect_return_resume_{pc}'
        if body.count(marker) != 1:
            raise ValueError(f'Original DEF41 effect-return resume changed at {pc}')
        body = body.replace(marker,f'{label}: {marker}',1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return ('Ldef41:\n'
            + f'    switch ({DETAIL}::run(s,[&](auto target,auto site,bool tail) {{\n'
            + '        dispatch(s,target,site,tail);\n'
            + '    })) {\n'
            + '    case 0: break;\n'
            + f'    case {DETAIL}::returned: return;\n'
            + ''.join(routes)
            + '    default: throw std::logic_error("Unexpected DEF41 effect-return continuation");\n'
            + '    }\n' + body)


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    original = function(canonical,'run_deae0')
    owner = function(prepared,'run_deae0')
    phase,current = SPAN.search(original),SPAN.search(owner)
    if (not phase or not current or digest(phase[0]) != ORIGINAL or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{pc}:') != 1 for pc in (ENTRY,'def71'))):
        raise ValueError('Canonical DEF41 effect-return owner changed')
    outside = original[:phase.start()] + original[phase.end():]
    if (outside.count('goto Ldef41;') != 1 or
            'case 0xdef41u:goto Ldef41;' not in outside):
        raise ValueError('Canonical DEF41 effect-return table ingress changed')
    if BEGIN_NATIVE in current[0]:
        # Reconstruct the exact prepared span from the authenticated canonical source.
        from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK
        from specialize_native_operands import group_literal_stack_pops
        reference,groups = group_literal_stack_pops(ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',phase[0]))
        if groups == 1 and current[0] == bound_stage(reference) and prepared.count(INCLUDE) == 1:
            return prepared, [ENTRY]
        raise ValueError('Unexpected bound DEF41 effect-return stage')
    if INCLUDE in prepared:
        raise ValueError('Unexpected DEF41 effect-return include')
    replacement = bound_stage(current[0])
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), [ENTRY]


BEGIN_NATIVE = f'    switch ({DETAIL}::run(s,'
