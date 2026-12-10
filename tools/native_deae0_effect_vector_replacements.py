"""Bind the original DEBDD effect-vector selection in Live Support DEAE0."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'debdd'
ENTRY_LABEL = 'Ldebdd'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_effect_vector.hpp"\n'
DETAIL = 'halo2::native_deae0_effect_vector'
SPAN = re.compile(r'^Ldebdd:[\s\S]*?(?=^Ldec38:)', re.M)
ORIGINAL = 'abdcf4acb00a9201ab0130117c02d74730aabc0a09294cb24700ea2e350fcfdb'
PREPARED = 'f6fa974fb54fc67eb69f84831c406a5bb9c7a9eb9da18405fa8b5dce95d3d025'
RESUMES = (
    'debe1', 'debe7', 'debf1', 'debf8', 'debfb', 'debfe', 'dec05', 'dec0c',
    'dec13', 'dec1d', 'dec20', 'dec23', 'dec2a', 'dec31',
)


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 21:
        raise ValueError('Original DEBDD effect vector sites changed')
    reference = reference.removeprefix('Ldebdd: ')
    routes = ['    case 0xdec38u: goto Ldec38;\n']
    for pc in RESUMES:
        label = f'L_deae0_effect_vector_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DEBDD effect vector resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DEBDD effect vector continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DEBDD effect vector changed')
    outside = original[:phase.start()] + original[phase.end():]
    if 'goto Ldec15;' in outside:
        raise ValueError('Canonical DEBDD effect vector ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DEBDD effect vector changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output or output.count(owner) != 1:
        raise ValueError('Prepared DEBDD effect vector ingress changed')
    body = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
