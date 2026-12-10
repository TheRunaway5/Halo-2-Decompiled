"""Bind original scalar contact fraction, branch routing and FFA30 call."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'fe726'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_fraction.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_fraction'
SPAN = re.compile(r'^Lfe726:[\s\S]*?(?=^Lfe7bb:)',re.M)
RAW_PIN = '5dc8b8514b293d77dc2b64896a822c1c0ee68f86c314e783ac828f83b353110c'
PREPARED_PIN = '167a9a22d1dbfba8f43dfcd164c8c94397acbdc2455a071258f216676528acc7'
CHILD_PIN = 'd50271acd3e2a4f7af205f9dda7d21e5b3b985d1dc77d1c3e8a0e80cab02ee02'
SITES = (
    'fe726','fe72c','fe732','fe736','fe73a','fe742','fe748','fe74e','fe752','fe75a','fe75d',
    'fe75e','fe761','fe764','fe766','fe76f','fe777','fe77a','fe77e','fe782','fe789','fe78b',
    'fe78e','fe78f','fe792','fe794','fe79c','fe7a4','fe7ab','fe7b0','fe7b4','fe7b9',
)
RESUMES = ('fe72c','fe732','fe742','fe748','fe74e','fe75a','fe76f','fe777','fe789',
           'fe79c','fe7a4','fe7ab','fe7b9')
EXITS = ('fe7bb','fe7d1','fe7d9')


def bound(reference):
    if digest(reference) != PREPARED_PIN or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared projectile contact fraction changed')
    body = reference.removeprefix('Lfe726: ')
    for before, after, expected in (
        ('_mm_mul_ss(',f'{DETAIL}::ordered_mul_ss(',3),
        ('_mm_sub_ss(',f'{DETAIL}::ordered_difference_ss(',3),
        ('_mm_add_ss(',f'{DETAIL}::ordered_add_ss(',1),
        ('_mm_div_ss(',f'{DETAIL}::divide(',1),
        ('s.push(0xfe7b4u,0xfe7b9u);','halo2::native_two_bone_solve::push_word(s,0xfe7b4u,0xfe7b9u);',1),
    ):
        if body.count(before) != expected:
            raise ValueError('Prepared projectile contact fraction operand changed')
        body = body.replace(before,after)
    routes = {pc:f'L{pc}' for pc in EXITS}
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_projectile_contact_fraction_resume_{pc}'
        body = body.replace(marker,f'{label}: {marker}',1)
        routes[pc] = label
    return (
        'Lfe726:\n'
        f'    switch ({DETAIL}::run(s, [&] {{ run_ffa30(s); }})) {{\n'
        '    case 0: break;\n'
        + ''.join(f'    case 0x{site}u: goto {route};\n' for site,route in routes.items())
        + '    default: throw std::logic_error("Unexpected projectile contact fraction continuation");\n'
        + '    }\n' + body
    )


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or
            digest(function(canonical,'run_ffa30')) != CHILD_PIN or raw.count('goto Lfe726;') != 1 or
            raw.count(SCOPE) != 1 or owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{pc}:') != 1 for pc in (ENTRY,*EXITS))):
        raise ValueError('Original projectile contact fraction owner, child or edges changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != reference or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile contact fraction')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), [ENTRY]
