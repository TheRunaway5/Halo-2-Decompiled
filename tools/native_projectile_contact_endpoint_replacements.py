"""Bind the original FE7D9 contact endpoint calculation and route selection."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'fe7d9'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_endpoint.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_endpoint'
JOIN = 'L_projectile_contact_query_fe82e'
SPAN = re.compile(
    rf'^Lfe7d9:[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xfe82eu\);))',
    re.M,
)
ORIGINAL = '36acdc7e1b8b2ec62f9a488e237114caf46bd1e75ff46add72422eba00eaf78b'
PREPARED = 'ae880fba1dc2304c9efded163a1809096deacee463dd9b31a7c38d4ef6e3cbb0'
RESUMES = ('fe7df', 'fe7ec', 'fe7f1', 'fe7fa', 'fe7ff', 'fe808', 'fe80e', 'fe814', 'fe81a', 'fe828')


def bound_stage(phase):
    if len(CALLBACK.findall(phase)) != 16:
        raise ValueError('Original projectile contact endpoint sites changed')
    phase = phase.removeprefix('Lfe7d9: ')
    phase = phase.replace('_mm_mul_ss(', f'{DETAIL}::ordered_mul_ss(')
    phase = phase.replace('_mm_add_ss(', f'{DETAIL}::ordered_add_ss(')
    routes = {'fe969': 'Lfe969', 'fe991': 'Lfe991', 'fe82e': JOIN}
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_projectile_endpoint_resume_{pc}'
        if phase.count(marker) != 1:
            raise ValueError(f'Projectile endpoint resume site changed at {pc}')
        phase = phase.replace(marker, f'{label}: {marker}', 1)
        routes[pc] = label
    return (
        f'Lfe7d9:\n    switch ({DETAIL}::run(s)) {{\n'
        + '    case 0: break;\n'
        + ''.join(f'    case 0x{pc}u: goto {target};\n' for pc,target in routes.items())
        + '    default: throw std::logic_error("Unexpected projectile endpoint continuation");\n'
        + '    }\n' + phase
    )


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    prepared = function(output, 'run_fdeb0')
    phase = SPAN.search(original)
    current = SPAN.search(prepared)
    if not phase or not current or digest(phase[0]) != ORIGINAL or original.count('goto Lfe7d9;') != 2:
        raise ValueError('Canonical projectile contact endpoint changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile contact endpoint source changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1 and prepared.count(JOIN+':') == 1:
        return output, [ENTRY]
    marker = 's.instruction_literal(0xfe82eu);'
    if (current[0] != reference or INCLUDE in output or output.count(prepared) != 1 or
            not prepared[current.end():].startswith(marker) or prepared.count(marker) != 1):
        raise ValueError('Prepared projectile contact endpoint changed')
    body = prepared[:current.start()]+bound+f'{JOIN}: '+prepared[current.end():]
    return INCLUDE+output.replace(prepared, body, 1), [ENTRY]
