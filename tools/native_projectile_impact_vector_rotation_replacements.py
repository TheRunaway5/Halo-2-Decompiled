"""Bind the original FE299 mixed x87/SSE impact-vector rotation."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_impact_vector_gate_replacements import JOIN as ENTRY_LABEL
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'fe299'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_impact_vector_rotation.hpp"\n'
DETAIL = 'halo2::native_projectile_impact_vector_rotation'
JOIN = 'L_projectile_impact_vector_fe3ca'
SPAN = re.compile(
    rf'^(?:{ENTRY_LABEL}:|[^\n]*instruction(?:_literal)?\(0xfe299u\);)'
    rf'[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xfe3cau\);))', re.M,
)
ORIGINAL = '2a1d00651c3c829990df9ef93c0053e777e3365873618ab1014098dbb1a22074'
PREPARED = 'c8a8e46d801694ddcc38d3d5acde18c81723b343c363ad77e2256a547ba73bf2'
RESUMES = (
    'fe29d', 'fe2a3', 'fe2a7', 'fe2ad', 'fe2b3', 'fe2b9', 'fe2c1', 'fe2cb', 'fe2e6',
    'fe2f9', 'fe2ff', 'fe305', 'fe32f', 'fe33c', 'fe350', 'fe356', 'fe35c', 'fe362',
    'fe36b', 'fe375', 'fe386', 'fe38c', 'fe392', 'fe398', 'fe3be', 'fe3c4',
)
X87 = {
    'fe299': (0, 1, 'fp.load(s.gp[4]+0x40u)'),
    'fe2a3': (1, 0, f'{DETAIL}::multiply_float(fp,s.gp[4]+0x20u)'),
    'fe2b9': (1, 1, 'fp.duplicate<0>()'),
    'fe2c1': (1, 0, f'{DETAIL}::sine()'),
    'fe2f2': (1, 0, 'fp.spill(0xfe2f2u,s.gp[4]+0xb0u,true)'),
    'fe2f9': (1, 0, f'{DETAIL}::cosine()'),
    'fe2fb': (1, 0, 'fp.spill(0xfe2fbu,s.gp[4]+0x60u,true)'),
}


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 68:
        raise ValueError('Original projectile impact-vector rotation sites changed')
    body = reference
    for intrinsic, operation in (('add', 'add'), ('sub', 'difference'), ('mul', 'mul')):
        namespace = 'native_world_leaves_detail' if operation == 'add' else 'native_tu15_leaves'
        body = body.replace(f'_mm_{intrinsic}_ss(', f'halo2::{namespace}::ordered_{operation}_ss(')
    for pc, (used, extra, operation) in X87.items():
        marker = f's.instruction_literal(0x{pc}u); '
        line, = (line for line in body.splitlines() if line.startswith(marker))
        fallback = line.removeprefix(marker)
        replacement = (marker + f'if (!halo2::native_projectile_collision_vector::literal_x87(s,{used},{extra},'
                       '[&](halo2::native_projectile_collision_vector::Arithmetic &fp) '
                       f'{{ {operation}; }})) {{ {fallback} }}')
        body = body.replace(line, replacement, 1)
    routes = [f'    case 0xfe3cau: goto {JOIN};\n', '    case 0xfe4dcu: goto Lfe4dc;\n']
    for pc in RESUMES:
        label = f'L_projectile_impact_rotation_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError(f'Projectile impact-vector rotation resume changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected projectile impact-vector rotation continuation");\n'
            '    }\n' + body)


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    owner = function(output, 'run_fdeb0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical projectile impact-vector rotation changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile impact-vector rotation changed')
    if owner.count(f'\n{JOIN}:') != 1 or owner.count('\nLfe4dc:') != 1:
        raise ValueError('Prepared projectile impact-vector rotation continuation changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != f'{ENTRY_LABEL}: '+reference or INCLUDE in output or output.count(owner) != 1:
        raise ValueError('Prepared projectile impact-vector rotation ingress changed')
    body = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
