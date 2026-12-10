"""Bind the original FEA79 projectile response-vector gate."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'fea79'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_response_vector_gate.hpp"\n'
DETAIL = 'halo2::native_projectile_response_vector_gate'
SPAN = re.compile(r'^Lfea79:[\s\S]*?(?=^Lfeabe:)', re.M)
ORIGINAL = 'c596efc8f81cd72476d602b37f966458de188b9fd34d704c24e0aaa615082dd9'
PREPARED = '8c78825718bf83a948e46dc9e5cdb68d3a41287137d928dd7e1afc3d9f8ee504'
RESUMES = ('fea7d', 'fea84', 'fea90', 'feaa2', 'feab1')


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 19:
        raise ValueError('Original projectile response-vector gate sites changed')
    body = reference.removeprefix('Lfea79: ')
    routes = {pc: f'L{pc}' for pc in ('feabe', 'fecc6')}
    for pc in RESUMES:
        label = f'L_projectile_response_gate_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError(f'Projectile response-vector gate resume site changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes[pc] = label
    return ('Lfea79:\n' + f'    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n'
            + ''.join(f'    case 0x{pc}u: goto {target};\n' for pc, target in routes.items())
            + '    default: throw std::logic_error("Unexpected projectile response-vector continuation");\n'
            '    }\n' + body)


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    prepared = function(output, 'run_fdeb0')
    phase = SPAN.search(original)
    current = SPAN.search(prepared)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical projectile response-vector gate changed')
    outside = original[:phase.start()] + original[phase.end():]
    ingress = re.findall(r'instruction\(0x([0-9a-f]+)u\);\}[^\n]*goto Lfea79;', outside)
    if ingress != ['fea2a', 'fea37']:
        raise ValueError('Canonical projectile response-vector gate ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile response-vector gate source changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output or output.count(prepared) != 1:
        raise ValueError('Prepared projectile response-vector gate changed')
    body = prepared[:current.start()] + bound + prepared[current.end():]
    return INCLUDE + output.replace(prepared, body, 1), [ENTRY]
