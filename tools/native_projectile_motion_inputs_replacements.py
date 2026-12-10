"""Bind the original FE6C5, FE6C8 and FE6E6 projectile motion inputs."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_motion_inputs.hpp"\n'
DETAIL = 'halo2::native_projectile_motion_inputs'
ENTRIES = ('fe6c5', 'fe6c8', 'fe6e6')
JOIN = 'fe726'
SPAN = re.compile(r'^Lfe6c5:[\s\S]*?(?=^Lfe726:)', re.M)
ORIGINAL = '838c4622cddc6ce467d867a5d42260994d9e7c1a89a945bfe1ad56532e3fbcb8'
PREPARED = '2348623a33b1d3685a381bc38bb9d38ac284e04af2dab678d5c8e2c242c09774'
RESUMES = (
    'fe6cb', 'fe6d8', 'fe6e0', 'fe6e4', 'fe6ea', 'fe6ed', 'fe6f0', 'fe6f4', 'fe6fa',
    'fe6fc', 'fe700', 'fe703', 'fe706', 'fe70a', 'fe70e', 'fe712', 'fe71a', 'fe722',
)


def bound_stage(phase):
    if len(CALLBACK.findall(phase)) != 27:
        raise ValueError('Original projectile motion input sites changed')
    phase = phase.replace('_mm_mul_ss(', f'{DETAIL}::ordered_mul_ss(')
    routes = [f'    case 0x{JOIN}u: goto L{JOIN};\n']
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_projectile_motion_inputs_resume_{pc}'
        if phase.count(marker) != 1:
            raise ValueError(f'Projectile motion inputs resume site changed at {pc}')
        phase = phase.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    for pc in ENTRIES:
        label = f'L{pc}: '
        if phase.count(label) != 1:
            raise ValueError(f'Projectile motion inputs ingress changed at {pc}')
        hook = (f'L{pc}:\n    switch ({DETAIL}::run(s, 0x{pc}u)) {{\n'
                '    case 0: break;\n' + ''.join(routes) +
                '    default: throw std::logic_error("Unexpected projectile motion inputs continuation");\n'
                '    }\n')
        phase = phase.replace(label, hook, 1)
    return phase


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    prepared = function(output, 'run_fdeb0')
    phase = SPAN.search(original)
    current = SPAN.search(prepared)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical projectile motion inputs changed')
    outside = original[:phase.start()] + original[phase.end():]
    ingress = re.findall(r'instruction\(0x([0-9a-f]+)u\);\}[^\n]*goto Lfe(?:6c5|6c8|6e6|714);', outside)
    if ingress != ['fe4f7', 'fe50c', 'fe521', 'fe690', 'fe6a1', 'fe6b2']:
        raise ValueError('Canonical projectile motion ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile motion input source changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, list(ENTRIES)
    if current[0] != reference or INCLUDE in output or output.count(prepared) != 1:
        raise ValueError('Prepared projectile motion inputs changed')
    body = prepared[:current.start()] + bound + prepared[current.end():]
    return INCLUDE + output.replace(prepared, body, 1), list(ENTRIES)
