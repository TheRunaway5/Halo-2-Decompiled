"""Bind the original TU1.5 projectile post-collision state transition."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'ff055'
DETAIL = 'halo2::native_projectile_state_transition'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_state_transition.hpp"\n'
SPAN = re.compile(r'^Lff055:[\s\S]*?(?=^Lff0c6:)',re.M)
RAW_PIN = '95c1ef296919134f9bd86fd0d1d0d5636c1cc568f34dadfcd25f144325103086'
PREPARED_PIN = 'aea2643d0ba4adf0a4c2c1e9973312618fa6dc29830819ca5abd8c60fe1f9616'
RESUMES = (
    'ff05d','ff06e','ff075','ff07c','ff080','ff088','ff08b','ff08f','ff093','ff09a',
    'ff0a8','ff0b4','ff0c1',
)


def bound(reference):
    if digest(reference) != PREPARED_PIN or not reference.startswith('Lff055: '):
        raise ValueError('Prepared projectile state transition changed')
    sites = CALLBACK.findall(reference)
    if len(sites) != 25 or sites[0] != ENTRY or not set(RESUMES).issubset(sites):
        raise ValueError('Prepared projectile state transition instruction sequence changed')
    body = reference.removeprefix('Lff055: ')
    routes = {pc:f'L{pc}' for pc in ('ff0ed','ff0c6','fefea')}
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_projectile_state_transition_resume_{pc}'
        body = body.replace(marker,f'{label}: {marker}',1)
        routes[pc] = label
    return ('Lff055:\n'
            + f'    switch ({DETAIL}::run(s)) {{\n'
            + '    case 0: break;\n'
            + ''.join(f'    case 0x{pc}u: goto {label};\n' for pc,label in routes.items())
            + '    default: throw std::logic_error("Unexpected projectile state transition continuation");\n'
            + '    }\n' + body)


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original,current = SPAN.search(raw),SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or raw.count(SCOPE) != 1 or
            owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{pc}:') != 1 for pc in (ENTRY,'ff077','fefea','ff0c6','ff0ed'))):
        raise ValueError('Original projectile state transition owner or edges changed')
    labels = set(re.findall(r'^L([0-9a-f]+):',original[0],re.M))
    outside = raw[:original.start()] + raw[original.end():]
    ingress = 'if(s.services.instruction){s.services.instruction(0xfefdau);} if(s.flags.zf)goto Lff055;'
    if (labels != {ENTRY,'ff077'} or outside.count(ingress) != 1 or
            outside.count('goto Lff055;') != 1 or 'goto Lff077;' in outside):
        raise ValueError('Original projectile state transition incoming edges changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != reference or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile state transition')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), [ENTRY]
