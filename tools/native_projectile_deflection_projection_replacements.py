"""Bind the original FEADF vector projection and normalization handoff."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_deflection_vector_replacements import JOIN as ENTRY_LABEL
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'feadf'
DETAIL = 'halo2::native_projectile_deflection_projection'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_deflection_projection.hpp"\n'
JOIN = 'L_projectile_deflection_projection_feb85'
SPAN = re.compile(
    rf'^(?:{ENTRY_LABEL}:|[^\n]*instruction(?:_literal)?\(0xfeadfu\);)'
    rf'[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xfeb85u\);))', re.M,
)
ORIGINAL = '1331b9cc48df1b11821b1108aad4eb09f4847025b9dba1b2bcf33d65c683a335'
PREPARED = '6929197bdef0a26af111f935d68f62975365f3f7d0d0152b3b2fdca50ac60ef6'
RESUMES = ('feae6', 'feaf2', 'feaf8', 'feafe', 'feb04', 'feb0a', 'feb10', 'feb74', 'feb7a', 'feb80')


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 37 or reference.count('s.push(0xfeb80u,0xfeb85u);') != 1:
        raise ValueError('Original projectile projection handoff changed')
    body = reference.replace('s.push(0xfeb80u,0xfeb85u);',
                             'halo2::native_two_bone_solve::push_word(s, 0xfeb80u, 0xfeb85u);')
    body = body.replace('_mm_mul_ss(', 'halo2::native_tu15_leaves::ordered_mul_ss(')
    body = body.replace('_mm_sub_ss(', 'halo2::native_tu15_leaves::ordered_difference_ss(')
    routes = [f'    case 0xfeb85u: goto {JOIN};\n', '    case 0xfeba6u: goto Lfeba6;\n']
    for pc in RESUMES:
        label = f'L_projectile_deflection_projection_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError(f'Projectile deflection projection resume site changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n    switch ({DETAIL}::run(s, [&s] {{ run_30bd0(s); }})) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected projectile normalization continuation");\n'
            '    }\n' + body)


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    prepared = function(output, 'run_fdeb0')
    phase = SPAN.search(original)
    current = SPAN.search(prepared)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical projectile deflection projection changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile deflection projection changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1 and prepared.count(JOIN+':') == 1:
        return output, [ENTRY]
    marker = 's.instruction_literal(0xfeb85u);'
    if (current[0] != f'{ENTRY_LABEL}: '+reference or INCLUDE in output or output.count(prepared) != 1 or
            not prepared[current.end():].startswith(marker) or prepared.count(marker) != 1 or
            prepared.count('\nLfeba6:') != 1):
        raise ValueError('Prepared projectile deflection projection continuation changed')
    body = prepared[:current.start()] + bound + f'{JOIN}: ' + prepared[current.end():]
    return INCLUDE + output.replace(prepared, body, 1), [ENTRY]
