"""Bind the TU1.5 projectile object scale and difficulty handoff."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_contact_object_gate_replacements import JOIN
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'fe149'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_object_scale.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_object_scale'
SPAN = re.compile(rf'^(?:{JOIN}:|[^\n]*instruction\(0xfe149u\);)[\s\S]*?(?=^Lfe197:)',re.M)
RAW_PIN = 'b26f8b775bee66098f743289e83577092d47d02226879e4daf96d833e562b39d'
PREPARED_PIN = 'd6be4ca9a48cddcbda729e10845da87c68c4342b151d04df62939d55e2430a66'
SITES = ('fe149','fe14f','fe154','fe157','fe15c','fe15f','fe163','fe169','fe16e','fe170',
         'fe173','fe179','fe17c','fe17e','fe184','fe186','fe188','fe18d','fe191')
RESUMES = ('fe14f','fe15c','fe15f','fe163','fe169','fe179','fe184','fe188','fe18d')


def bound(reference):
    if digest(reference) != PREPARED_PIN or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared projectile object scale changed')
    body = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    body = body.replace('s.flags.shift(s.reg(2,4,0),s.reg(1,1,0),4)',f'{DETAIL}::shifted_object_mask(s)',1)
    body = body.replace('_mm_mul_ss(',f'{DETAIL}::ordered_mul_ss(',1)
    routes = {'fe197':'Lfe197'}
    for pc in RESUMES:
        resume = f'L_projectile_contact_object_scale_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError('Original projectile object scale resume changed')
        body = body.replace(marker,f'{resume}: {marker}',1)
        routes[pc] = resume
    return (
        f'{JOIN}:\n'
        f'    switch ({DETAIL}::run(s, [&](auto target, auto site, bool tail) {{\n'
        '        dispatch(s,target,site,tail);\n'
        '    })) {\n'
        '    case 0: break;\n'
        + ''.join(f'    case 0x{pc}u: goto {route};\n' for pc,route in routes.items())
        + '    default: throw std::logic_error("Unexpected projectile object scale continuation");\n'
        + '    }\n' + body
    )


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or
            raw.count(SCOPE) != 1 or owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            any(owner.count(f'\n{label}:') != 1 for label in (JOIN,'Lfe197'))):
        raise ValueError('Original projectile object scale owner or edge changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != f'{JOIN}: ' + reference or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile object scale')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), [ENTRY]
