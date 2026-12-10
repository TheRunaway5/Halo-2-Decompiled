"""Bind the original DEB90 vector-source selection in Live Support DEAE0."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'deb90'
ENTRY_LABEL = 'L_native_deae0_deb90'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_vector_source.hpp"\n'
DETAIL = 'halo2::native_deae0_vector_source'
SPAN = re.compile(
    rf'^(?:{ENTRY_LABEL}:|[^\n]*instruction(?:_literal)?\(0x{ENTRY}u\);)[\s\S]*?(?=^Ldebdd:)', re.M,
)
ORIGINAL = 'acdc3d09949a606a7ce8505413c662607f8f665d3fd1167fa4d7bfab2a61ca4f'
PREPARED = '50bf5057e1c5be543cc8b71e10d9f9d59aa75e96b9364afdacd3498b0594db8e'
RESUMES = (
    'deb93', 'deb96', 'deb99', 'deba0', 'deba5', 'debaa', 'debaf', 'debb5',
    'debbb', 'debc1', 'debc9', 'debcb', 'debce', 'debd1', 'debd5', 'debd9',
)


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 20:
        raise ValueError('Original DEB90 vector source sites changed')
    routes = ['    case 0xdebddu: goto Ldebdd;\n']
    for pc in RESUMES:
        label = f'L_deae0_vector_source_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DEB90 vector source resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DEB90 vector source continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DEB90 vector source changed')
    outside = original[:phase.start()] + original[phase.end():]
    if 'goto Ldebc3;' in outside:
        raise ValueError('Canonical DEB90 vector source ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DEB90 vector source changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if (current[0] not in (reference, f'{ENTRY_LABEL}: '+reference) or INCLUDE in output or
            output.count(owner) != 1):
        raise ValueError('Prepared DEB90 vector source ingress changed')
    body = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
