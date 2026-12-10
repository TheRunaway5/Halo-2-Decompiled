"""Bind the original projectile removal call before the FF0ED epilogue."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'ff0e7'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_post_collision_removal.hpp"\n'
DETAIL = 'halo2::native_projectile_post_collision_removal'
SPAN = re.compile(r'^Lff0e7:[\s\S]*?(?=^Lff0ed:)',re.M)
RAW_PIN = '36cd7b99731e60c525a726ef6e46742bc8effc9eb127aea22715ebfc037249d1'
PREPARED_PIN = '6d8595176d8135ece8b135daf74006462c764f895173a2ff895989eb1afc2b15'
CHILD_PIN = 'ae410841c2e6ff6b2a5b2c1bd59e340a643744732a68dae6f25d2494e6f282cf'
SITES = ('ff0e7','ff0e8')
RESUME = 'L_projectile_post_collision_removal_resume_ff0e8'


def bound(reference):
    if digest(reference) != PREPARED_PIN or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared projectile post-collision removal changed')
    body = reference.removeprefix('Lff0e7: ').replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    body = body.replace('s.instruction_literal(0xff0e8u);',f'{RESUME}: s.instruction_literal(0xff0e8u);',1)
    return (
        'Lff0e7:\n'
        f'    switch ({DETAIL}::run(s, [&] {{ run_ba570(s); }})) {{\n'
        '    case 0: break;\n'
        f'    case 0xff0e8u: goto {RESUME};\n'
        '    case 0xff0edu: goto Lff0ed;\n'
        '    default: throw std::logic_error("Unexpected projectile post-collision removal continuation");\n'
        '    }\n' + body
    )


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or
            digest(function(canonical,'run_ba570')) != CHILD_PIN or raw.count(SCOPE) != 1 or
            owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{pc}:') != 1 for pc in (ENTRY,'ff0ed'))):
        raise ValueError('Original projectile post-collision removal owner or edge changed')
    outside = raw[:original.start()] + raw[original.end():]
    ingress = re.findall(r'instruction\(0x([0-9a-f]+)u\);\}[^\n]*goto Lff0e7;',outside)
    if ingress != ['feff3','ff016'] or outside.count('goto Lff0e7;') != len(ingress):
        raise ValueError('Original projectile post-collision removal incoming edges changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != reference or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile post-collision removal')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), [ENTRY]
