"""Bind the original FEABE vector packet and normalization handoff."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'feabe'
DETAIL = 'halo2::native_projectile_deflection_vector'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_deflection_vector.hpp"\n'
JOIN = 'L_projectile_deflection_vector_feadf'
SPAN = re.compile(rf'^Lfeabe:[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xfeadfu\);))', re.M)
ORIGINAL = '1f8222c48e4519e706baa9e70ac485ff487b76e45deaf2eca7d892ea35a8619f'
PREPARED = 'e28e238027e6f7f50d3937fbb2a49dc8aa88ca6606278830dddf6c2066c40996'
RESUMES = ('feac2', 'feac6', 'feaca', 'feace', 'fead6', 'feada')


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 8 or reference.count('s.push(0xfeadau,0xfeadfu);') != 1:
        raise ValueError('Original projectile normalization handoff changed')
    body = reference.removeprefix('Lfeabe: ').replace(
        's.push(0xfeadau,0xfeadfu);', 'halo2::native_two_bone_solve::push_word(s, 0xfeadau, 0xfeadfu);')
    routes = [f'    case 0xfeadfu: goto {JOIN};\n']
    for pc in RESUMES:
        label = f'L_projectile_deflection_vector_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError(f'Projectile deflection vector resume site changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return ('Lfeabe:\n' + f'    switch ({DETAIL}::run(s, [&s] {{ run_30bd0(s); }})) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected projectile normalization continuation");\n'
            '    }\n' + body)


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    prepared = function(output, 'run_fdeb0')
    phase = SPAN.search(original)
    current = SPAN.search(prepared)
    if not phase or not current or digest(phase[0]) != ORIGINAL or original.count('goto Lfeabe;') != 2:
        raise ValueError('Canonical projectile deflection vector changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile deflection vector changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1 and prepared.count(JOIN+':') == 1:
        return output, [ENTRY]
    marker = 's.instruction_literal(0xfeadfu);'
    if (current[0] != reference or INCLUDE in output or output.count(prepared) != 1 or
            not prepared[current.end():].startswith(marker) or prepared.count(marker) != 1):
        raise ValueError('Prepared projectile deflection vector continuation changed')
    body = prepared[:current.start()] + bound + f'{JOIN}: ' + prepared[current.end():]
    return INCLUDE + output.replace(prepared, body, 1), [ENTRY]
