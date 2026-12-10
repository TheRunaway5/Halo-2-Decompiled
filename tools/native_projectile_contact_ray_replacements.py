"""Bind the original FE82E projectile ray request and return branches."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_collision_step_replacements import BOUND as HIT_ADVANCE
from native_projectile_contact_endpoint_replacements import JOIN as ENTRY_LABEL
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'fe82e'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_ray.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_ray'
JOIN = 'L_projectile_contact_ray_fe855'
SPAN = re.compile(
    rf'^(?:{ENTRY_LABEL}:|[^\n]*instruction(?:_literal)?\(0x{ENTRY}u\);)'
    rf'[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xfe855u\);|{re.escape(HIT_ADVANCE)}))',
    re.M,
)
ORIGINAL = '6d403e07dbf9db6d38467a09f3f063465fe7d59774c092cc4162e32bafa0462e'
PREPARED = '59544dedeac3fac21d76bfb78e1a42d6af5f016aac30d74d2792672f4cf9a06b'
RESUMES = ('fe835', 'fe83d', 'fe848', 'fe84d')


def bound_stage(phase):
    if len(CALLBACK.findall(phase)) != 9:
        raise ValueError('Original projectile contact-ray sites changed')
    for pc in ('fe83c', 'fe848'):
        push = f's.push(0x{pc}u,'
        if phase.count(push) != 1:
            raise ValueError(f'Projectile contact-ray push changed at {pc}')
        phase = phase.replace(push, f'halo2::native_two_bone_solve::push_word(s, 0x{pc}u, ')
    routes = {'fe855': JOIN, 'fe97c': 'Lfe97c'}
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_projectile_contact_ray_resume_{pc}'
        if phase.count(marker) != 1:
            raise ValueError(f'Projectile contact-ray resume site changed at {pc}')
        phase = phase.replace(marker, f'{label}: {marker}', 1)
        routes[pc] = label
    return (
        f'{ENTRY_LABEL}:\n    switch ({DETAIL}::run(s, [&s] {{ run_101030(s); }})) {{\n'
        + '    case 0: break;\n'
        + ''.join(f'    case 0x{pc}u: goto {target};\n' for pc, target in routes.items())
        + '    default: throw std::logic_error("Unexpected projectile contact-ray continuation");\n'
        + '    }\n' + phase
    )


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    prepared = function(output, 'run_fdeb0')
    phase = SPAN.search(original)
    current = SPAN.search(prepared)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical projectile contact-ray block changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile contact-ray source changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1 and prepared.count(JOIN+':') == 1:
        return output, [ENTRY]
    if (current[0] != f'{ENTRY_LABEL}: '+reference or INCLUDE in output or
            output.count(prepared) != 1 or prepared.count('\nLfe97c:') != 1):
        raise ValueError('Prepared projectile contact-ray block changed')
    body = prepared[:current.start()] + bound + f'{JOIN}:\n' + prepared[current.end():]
    return INCLUDE + output.replace(prepared, body, 1), [ENTRY]
