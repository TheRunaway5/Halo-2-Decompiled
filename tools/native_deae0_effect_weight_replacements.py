"""Bind the original DEC51 effect-weight branch and genuine E1FB0 handoff."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'dec51'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_effect_weight.hpp"\n'
DETAIL = 'halo2::native_deae0_effect_weight'
SPAN = re.compile(r'^Ldec51:[\s\S]*?(?=^Ldecb8:)', re.M)
ORIGINAL = '398801e86b45bb3eed180143c744a5e6d6f64f9bb4e649d2beb6823d905ea4d6'
PREPARED = '6c2260a15f82006f32829123615f93e428c587e878a8b309e52aea956c30a8ae'
RESUMES = ('dec58','dec60','dec6a','dec70','dec79','dec7f','dec86','dec8d',
           'dec95','dec9a','deca2','decaa','decae')


def bound_stage(reference):
    sites = CALLBACK.findall(reference)
    if (digest(reference) != PREPARED or len(sites) != 23 or sites[0] != ENTRY or sites[-1] != 'decb6'
            or not set(RESUMES).issubset(sites) or reference.count('goto Ldecb8;') != 3
            or not reference.endswith('goto Ldecbf;\n') or
            reference.count('s.push(0xdec88u,0xdec8du);run_e1fb0(s);') != 1):
        raise ValueError('Original DEC51 effect-weight sites changed')
    body = reference.removeprefix('Ldec51: ')
    for original,exact,count in (
        ('s.push(', 'halo2::native_two_bone_solve::push_word(s,',1),
        ('s.flags.right(s.reg(2,4,0),0x2u,4,false)', f'{DETAIL}::shift_mode_bits(s)',1),
        ('_mm_mul_ss(', f'{DETAIL}::ordered_mul_ss(',2),
        ('_mm_sub_ss(', f'{DETAIL}::ordered_difference_ss(',1),
    ):
        if body.count(original) != count:
            raise ValueError('Prepared DEC51 effect-weight operand changed')
        body = body.replace(original,exact)
    routes = {'decb8':'Ldecb8','decbf':'Ldecbf'}
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_deae0_effect_weight_resume_{pc}'
        if body.count(marker) != 1:
            raise ValueError(f'Original DEC51 effect-weight resume changed at {pc}')
        body = body.replace(marker,f'{label}: {marker}',1)
        routes[pc] = label
    return ('Ldec51:\n'
            + f'    switch ({DETAIL}::run(s,[&]() {{ run_e1fb0(s); }})) {{\n'
            + '    case 0: break;\n'
            + ''.join(f'    case 0x{pc}u: goto {label};\n' for pc,label in routes.items())
            + '    default: throw std::logic_error("Unexpected DEC51 effect-weight continuation");\n'
            + '    }\n' + body)


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    original = function(canonical,'run_deae0')
    owner = function(prepared,'run_deae0')
    phase,current = SPAN.search(original),SPAN.search(owner)
    if (not phase or not current or digest(phase[0]) != ORIGINAL or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{pc}:') != 1 for pc in (ENTRY,'decb8','decbf'))):
        raise ValueError('Canonical DEC51 effect-weight owner changed')
    outside = original[:phase.start()] + original[phase.end():]
    if (outside.count('goto Ldec51;') != 1 or
            'instruction(0xdec40u);} if(!s.flags.zf)goto Ldec51;' not in outside):
        raise ValueError('Canonical DEC51 effect-weight ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',phase[0])
    replacement = bound_stage(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != reference or INCLUDE in prepared:
        raise ValueError('Prepared DEC51 effect-weight owner changed')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), [ENTRY]
