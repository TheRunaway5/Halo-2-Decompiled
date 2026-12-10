"""Bind the authentic post-collision request frame and 101330 call."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_projectile_update_boundaries_replacements import SCOPE


ENTRY = 'ff0c6'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_post_collision_request.hpp"\n'
DETAIL = 'halo2::native_projectile_post_collision_request'
SPAN = re.compile(r'^Lff0c6:[\s\S]*?(?=^Lff0e7:)',re.M)
RAW_PIN = '8154bcbeb86714f5fde86c59e060437282fb6a4787374b2e54bb4d71a86ca46c'
PREPARED_PIN = 'b9e9572f85c0468ef70aabe8b27629e91f7042b5d70659a47a9d450c58e20ccc'
CHILD_PIN = 'f8c4d399ea6217ea64f2be088a4e379691f506ff5a68224c3602f2ec0fd89ae1'
SITES = ('ff0c6','ff0cc','ff0d0','ff0d7','ff0da','ff0db','ff0dc','ff0dd','ff0e2')
RESUMES = ('ff0cc','ff0d0','ff0d7','ff0db','ff0dc','ff0dd','ff0e2')


def bound(reference):
    if digest(reference) != PREPARED_PIN or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared projectile post-collision request changed')
    body = reference.removeprefix('Lff0c6: ')
    body = body.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    routes = {'fefea':'Lfefea'}
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_projectile_post_collision_request_resume_{pc}'
        body = body.replace(marker,f'{label}: {marker}',1)
        routes[pc] = label
    return (
        'Lff0c6:\n'
        f'    switch ({DETAIL}::run(s, [&] {{ run_101330(s); }})) {{\n'
        '    case 0: break;\n'
        + ''.join(f'    case 0x{pc}u: goto {route};\n' for pc,route in routes.items())
        + '    default: throw std::logic_error("Unexpected projectile post-collision request continuation");\n'
        + '    }\n' + body
    )


def install(canonical, prepared):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return prepared, []
    raw = function(canonical,'run_fdeb0')
    owner = function(prepared,'run_fdeb0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != RAW_PIN or
            digest(function(canonical,'run_101330')) != CHILD_PIN or raw.count(SCOPE) != 1 or
            owner.count(SCOPE) != 1 or prepared.count(owner) != 1 or
            any(owner.count(f'\nL{pc}:') != 1 for pc in (ENTRY,'fefea','ff0e7','ff0ed'))):
        raise ValueError('Original projectile post-collision request owner or edge changed')
    outside = raw[:original.start()] + raw[original.end():]
    ingress = re.findall(r'instruction\(0x([0-9a-f]+)u\);\}[^\n]*goto Lff0c6;',outside)
    if ingress != ['ff080','ff09f'] or outside.count('goto Lff0c6;') != len(ingress):
        raise ValueError('Original projectile post-collision request incoming edges changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);',original[0])
    replacement = bound(reference)
    if current[0] == replacement and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != reference or INCLUDE in prepared:
        raise ValueError('Unexpected prepared projectile post-collision request')
    body = owner[:current.start()] + replacement + owner[current.end():]
    return INCLUDE + prepared.replace(owner,body,1), [ENTRY]
