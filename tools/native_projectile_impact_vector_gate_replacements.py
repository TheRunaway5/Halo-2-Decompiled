"""Bind the original FE283 impact-vector setup and normalization handoff."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'fe283'
DETAIL = 'halo2::native_projectile_impact_vector_gate'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_impact_vector_gate.hpp"\n'
JOIN = 'L_projectile_impact_vector_gate_fe299'
SPAN = re.compile(rf'^Lfe283:[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xfe299u\);))', re.M)
ORIGINAL = 'dab460506a7e4b6ceab858725ff81a04ec3257ef0238f6434a7f40a1729f13d0'
PREPARED = '4efd0f0cd3adea9cf503e1e34174c0c73cca4369d27434b5551ef969c4a3d52a'
RESUMES = ('fe28c', 'fe293')


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 4 or reference.count('s.push(0xfe287u,0xfe28cu);') != 1:
        raise ValueError('Original projectile normalization handoff changed')
    body = reference.removeprefix('Lfe283: ').replace(
        's.push(0xfe287u,0xfe28cu);', 'halo2::native_two_bone_solve::push_word(s, 0xfe287u, 0xfe28cu);')
    routes = [f'    case 0xfe299u: goto {JOIN};\n', '    case 0xfe4d7u: goto Lfe4d7;\n']
    for pc in RESUMES:
        label = f'L_projectile_impact_vector_gate_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError(f'Projectile deflection vector resume site changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return ('Lfe283:\n' + f'    switch ({DETAIL}::run(s, [&s] {{ run_30bd0(s); }})) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected projectile normalization continuation");\n'
            '    }\n' + body)


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    prepared = function(output, 'run_fdeb0')
    phase = SPAN.search(original)
    current = SPAN.search(prepared)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical projectile impact-vector gate changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile impact-vector gate changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1 and prepared.count(JOIN+':') == 1:
        return output, [ENTRY]
    marker = 's.instruction_literal(0xfe299u);'
    if (current[0] != reference or INCLUDE in output or output.count(prepared) != 1 or
            not prepared[current.end():].startswith(marker) or prepared.count(marker) != 1):
        raise ValueError('Prepared projectile impact-vector gate continuation changed')
    body = prepared[:current.start()] + bound + f'{JOIN}: ' + prepared[current.end():]
    return INCLUDE + output.replace(prepared, body, 1), [ENTRY]
