"""Bind the original FE585 contact-motion preparation block."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'fe585'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_motion.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_motion'
JOIN = 'L_projectile_contact_motion_fe665'
SPAN = re.compile(
    rf'^Lfe585:[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xfe665u\);))',
    re.M,
)
ORIGINAL = 'd1fb4ff308e6d81f5f0c7eeacfe99ee5b20a22f686297a8b84a5a9ff8429af9a'
PREPARED = 'a6c96139fc3421fba464c4e356e8f94f6483e66fbacc6b185fe0767d2390a197'
RESUMES = (
    'fe58d', 'fe595', 'fe59e', 'fe5a7', 'fe5b0', 'fe5bc', 'fe5c4', 'fe5cf',
    'fe5d7', 'fe5dd', 'fe5e5', 'fe5ed', 'fe5f1', 'fe5fb', 'fe60f', 'fe615',
    'fe61f', 'fe627', 'fe639', 'fe641', 'fe653', 'fe659', 'fe65f',
)


def bound_stage(phase):
    if len(CALLBACK.findall(phase)) != 37:
        raise ValueError('Original projectile contact-motion sites changed')
    phase = phase.removeprefix('Lfe585: ')
    phase = phase.replace('_mm_mul_ss(', f'{DETAIL}::ordered_mul_ss(')
    phase = phase.replace('_mm_add_ss(', f'{DETAIL}::ordered_add_ss(')
    routes = {'fe665': JOIN}
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_projectile_contact_motion_resume_{pc}'
        if phase.count(marker) != 1:
            raise ValueError(f'Projectile contact-motion resume site changed at {pc}')
        phase = phase.replace(marker, f'{label}: {marker}', 1)
        routes[pc] = label
    return (
        f'Lfe585:\n    switch ({DETAIL}::run(s)) {{\n'
        + '    case 0: break;\n'
        + ''.join(f'    case 0x{pc}u: goto {target};\n' for pc, target in routes.items())
        + '    default: throw std::logic_error("Unexpected projectile contact-motion continuation");\n'
        + '    }\n' + phase
    )


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    prepared = function(output, 'run_fdeb0')
    phase = SPAN.search(original)
    current = SPAN.search(prepared)
    if not phase or not current or digest(phase[0]) != ORIGINAL or original.count('goto Lfe585;') != 2:
        raise ValueError('Canonical projectile contact-motion block changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile contact-motion source changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1 and prepared.count(JOIN+':') == 1:
        return output, [ENTRY]
    marker = 's.instruction_literal(0xfe665u);'
    if (current[0] != reference or INCLUDE in output or output.count(prepared) != 1 or
            not prepared[current.end():].startswith(marker) or prepared.count(marker) != 1):
        raise ValueError('Prepared projectile contact-motion block changed')
    body = prepared[:current.start()]+bound+f'{JOIN}: '+prepared[current.end():]
    return INCLUDE+output.replace(prepared, body, 1), [ENTRY]
