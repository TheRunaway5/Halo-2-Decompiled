"""Bind the original FE6A3 contact-length limit and state call."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_contact_length_replacements import LANDING
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'fe6a3'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_length_limit.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_length_limit'
SPAN = re.compile(rf'^(?:{LANDING}:|[^\n]*instruction(?:_literal)?\(0x{ENTRY}u\);)[\s\S]*?(?=^Lfe6c5:)', re.M)
ORIGINAL = '25635026fec2ee0fdcf0ed8b8237e7e4c6e0ac1030f251b273d842f495009eaf'
PREPARED = 'cc6f9ef32bed5a04709db6564d1c270f7b3f7c44363eaa2c2a9454ffe4d90ee7'
RESUMES = ('fe6ab', 'fe6b2', 'fe6bb')


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 6 or reference.count('s.push(0xfe6c0u,0xfe6c5u);') != 1:
        raise ValueError('Original projectile length limit sites changed')
    body = reference.replace('s.push(0xfe6c0u,0xfe6c5u);',
                             'halo2::native_two_bone_solve::push_word(s, 0xfe6c0u, 0xfe6c5u);')
    routes = ['    case 0xfe6c5u: goto Lfe6c5;\n']
    for pc in RESUMES:
        label = f'L_projectile_length_limit_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError(f'Projectile length limit resume site changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{LANDING}:\n    switch ({DETAIL}::run(s, [&s] {{ run_ffa30(s); }})) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected projectile length limit continuation");\n'
            '    }\n' + body)


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    prepared = function(output, 'run_fdeb0')
    phase = SPAN.search(original)
    current = SPAN.search(prepared)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical projectile length limit changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile length limit changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != f'{LANDING}: '+reference or INCLUDE in output or output.count(prepared) != 1:
        raise ValueError('Prepared projectile length limit ingress changed')
    body = prepared[:current.start()] + bound + prepared[current.end():]
    return INCLUDE + output.replace(prepared, body, 1), [ENTRY]
