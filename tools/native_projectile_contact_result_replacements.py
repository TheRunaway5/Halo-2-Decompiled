"""Bind the special-contact and missed-ray joins before original FE997."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_result.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_result'
ENTRIES = ('fe969', 'fe97c', 'fe991')
SPAN = re.compile(r'^Lfe969:[\s\S]*?(?=^Lfe997:)', re.M)
ORIGINAL = 'b4d096c300450fa64af8cd60933660b575a733d4470ba21acb3ab9c6ec41290d'
PREPARED = '88b6fdffaa167a6773470f7a53e372d9592e15444e5738c81daa80a820e6902d'
RESUMES = ('fe970', 'fe97a', 'fe982', 'fe988', 'fe98e')


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 9 or reference.count('s.push(0xfe975u,0xfe97au);') != 1:
        raise ValueError('Original projectile contact result sites changed')
    body = reference.replace('s.push(0xfe975u,0xfe97au);',
                             'halo2::native_two_bone_solve::push_word(s, 0xfe975u, 0xfe97au);')
    routes = ['    case 0xfe997u: goto Lfe997;\n']
    for pc in RESUMES:
        label = f'L_projectile_contact_result_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError(f'Projectile contact result resume site changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    for pc in ENTRIES:
        label = f'L{pc}: '
        if body.count(label) != 1:
            raise ValueError(f'Projectile contact result ingress changed at {pc}')
        hook = (f'L{pc}:\n    switch ({DETAIL}::run(s, 0x{pc}u, [&s] {{ run_ffa30(s); }})) {{\n'
                '    case 0: break;\n' + ''.join(routes) +
                '    default: throw std::logic_error("Unexpected projectile contact result continuation");\n'
                '    }\n')
        body = body.replace(label, hook, 1)
    return body


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    prepared = function(output, 'run_fdeb0')
    phase = SPAN.search(original)
    current = SPAN.search(prepared)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical projectile contact result changed')
    outside = original[:phase.start()] + original[phase.end():]
    ingress = re.findall(r'instruction\(0x([0-9a-f]+)u\);\}[^\n]*goto Lfe(?:969|97c|991);', outside)
    if ingress != ['fe81a', 'fe828', 'fe84f']:
        raise ValueError('Canonical projectile contact result ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile contact result source changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, list(ENTRIES)
    if current[0] != reference or INCLUDE in output or output.count(prepared) != 1:
        raise ValueError('Prepared projectile contact result changed')
    body = prepared[:current.start()] + bound + prepared[current.end():]
    return INCLUDE + output.replace(prepared, body, 1), list(ENTRIES)
