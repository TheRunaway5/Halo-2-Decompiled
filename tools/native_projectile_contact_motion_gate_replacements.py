"""Bind the original FE4EB projectile contact-motion gate."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'fe4eb'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_motion_gate.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_motion_gate'
SPAN = re.compile(r'^Lfe4eb:[\s\S]*?(?=^Lfe585:)', re.M)
ORIGINAL = 'ed01b95e50c37d076ad0d9af8e3554cb4d7ca6e22985f4a037bcd8083925c395'
PREPARED = '65c218f12722729fbd68f01a41a5d35efd1457f882f5355c34454da4bd7dfee4'
RESUMES = (
    'fe4f1', 'fe505', 'fe51a', 'fe52f', 'fe537', 'fe53f', 'fe544', 'fe547',
    'fe54a', 'fe556', 'fe560', 'fe567', 'fe56e', 'fe57d',
)


def bound_stage(phase):
    if len(CALLBACK.findall(phase)) != 34:
        raise ValueError('Original projectile contact-motion gate sites changed')
    phase = phase.removeprefix('Lfe4eb: ')
    phase = phase.replace('_mm_mul_ss(', f'{DETAIL}::ordered_mul_ss(')
    phase = phase.replace('_mm_sub_ss(', f'{DETAIL}::ordered_difference_ss(')
    routes = {pc: f'L{pc}' for pc in ('fe585', 'fe6c8', 'fe6e6')}
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_projectile_contact_motion_gate_resume_{pc}'
        if phase.count(marker) != 1:
            raise ValueError(f'Projectile contact-motion gate resume site changed at {pc}')
        phase = phase.replace(marker, f'{label}: {marker}', 1)
        routes[pc] = label
    return (
        f'Lfe4eb:\n    switch ({DETAIL}::run(s)) {{\n'
        + '    case 0: break;\n'
        + ''.join(f'    case 0x{pc}u: goto {target};\n' for pc, target in routes.items())
        + '    default: throw std::logic_error("Unexpected projectile contact-motion gate continuation");\n'
        + '    }\n' + phase
    )


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    prepared = function(output, 'run_fdeb0')
    phase = SPAN.search(original)
    current = SPAN.search(prepared)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical projectile contact-motion gate changed')
    outside = original[:phase.start()] + original[phase.end():]
    if outside.count('goto Lfe4eb;') != 1 or 'goto Lfe575;' in outside:
        raise ValueError('Canonical projectile contact-motion gate ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile contact-motion gate source changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if (current[0] != reference or INCLUDE in output or output.count(prepared) != 1 or
            any(prepared.count(f'\nL{pc}:') != 1 for pc in ('fe585', 'fe6c8', 'fe6e6'))):
        raise ValueError('Prepared projectile contact-motion gate changed')
    body = prepared[:current.start()] + bound + prepared[current.end():]
    return INCLUDE + output.replace(prepared, body, 1), [ENTRY]
