"""Bind DEAE0's scalar adjustment around the original E1B40 child."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df42d'
JOIN = 'Ldf49f'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_effect_scalar_adjustment.hpp"\n'
DETAIL = 'halo2::native_deae0_effect_scalar_adjustment'
SPAN = re.compile(r'^Ldf42d:[\s\S]*?(?=^Ldf49f:)', re.M)
ORIGINAL = 'a4926f771cae423c0c2c5e9ec36df95b54c9ace64b86c43e70c502d187602913'
PREPARED = '2f460f37e5ada228b17c2c939c5af4c5998ee9af4e790b64e67f44fa22b68f3d'
SITES = ('df42d', 'df433', 'df437', 'df438', 'df43c', 'df43d', 'df441', 'df446',
         'df44c', 'df454', 'df45a', 'df45d', 'df45f', 'df462', 'df46a', 'df471',
         'df477', 'df47f', 'df485', 'df489', 'df492', 'df496')
RESUMES = ('df433', 'df438', 'df43d', 'df446', 'df44c', 'df454', 'df45a',
           'df46a', 'df471', 'df477', 'df47f', 'df485', 'df492')
NEXT = 'Ldf49f:\n    switch (halo2::native_deae0_default_effect_frame::run(s, true)) {\n'


def bound_stage(reference):
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES or
            reference.count('s.push(0xdf441u,0xdf446u);run_e1b40(s);') != 1 or
            reference.count('goto Ldf462;') != 1):
        raise ValueError('Prepared DF42D scalar adjustment changed')
    body = reference.removeprefix('Ldf42d: ')
    body = body.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    body = body.replace('_mm_mul_ss(', f'{DETAIL}::ordered_mul_ss(')
    body = body.replace('_mm_add_ss(', f'{DETAIL}::ordered_add_ss(')
    resumes = []
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_deae0_effect_scalar_adjustment_resume_{pc}'
        if body.count(marker) != 1:
            raise ValueError(f'DF42D scalar adjustment resume changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        resumes.append(f'    case 0x{pc}u: goto {label};\n')
    return ('Ldf42d:\n'
            f'    switch ({DETAIL}::run(s, [&]() {{ run_e1b40(s); }})) {{\n'
            '    case 0: break;\n'
            f'    case 0xdf49fu: goto {JOIN};\n'
            + ''.join(resumes)
            + '    default: throw std::logic_error("Unexpected DF42D scalar adjustment continuation");\n'
              '    }\n' + body)


def install(canonical, output):
    original_owner = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    original, current = SPAN.search(original_owner), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != ORIGINAL or
            output.count(owner) != 1 or owner.count('\nLdf42d:') != 1 or
            not owner[current.end():].startswith(NEXT)):
        raise ValueError('Canonical DF42D scalar adjustment or prepared DF49F join changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output:
        raise ValueError('Prepared DF42D scalar adjustment ingress changed')
    owner_replacement = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, owner_replacement, 1), [ENTRY]
