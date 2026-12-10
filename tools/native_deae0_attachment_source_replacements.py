"""Bind the original DED37 effect attachment source selection."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'ded37'
ENTRY_LABEL = 'Lded37'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_attachment_source.hpp"\n'
DETAIL = 'halo2::native_deae0_attachment_source'
SPAN = re.compile(r'^Lded37:[\s\S]*?(?=^Lded79:)', re.M)
ORIGINAL = 'b49c8b5e3a3fa57229a17dd9787919bcd24d664a1708003fe66ec35e79ead921'
PREPARED = '75ca38ce12bf49c3fe86e25d70ee13ebb64fcbbcb98fd76d3fb0ba72467bcea2'
RESUMES = ('ded3d', 'ded48', 'ded52', 'ded5a', 'ded64', 'ded6f')


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 17:
        raise ValueError('Original DED37 attachment source sites changed')
    reference = reference.removeprefix('Lded37: ')
    routes = ['    case 0xded79u: goto Lded79;\n']
    for pc in RESUMES:
        label = f'L_deae0_attachment_source_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DED37 attachment source resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DED37 attachment source continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DED37 attachment source changed')
    outside = original[:phase.start()] + original[phase.end():]
    if outside.count('goto Lded37;') != 3 or re.search(r'goto Lded(?:69|72);', outside):
        raise ValueError('Canonical DED37 attachment source ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DED37 attachment source changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output or output.count(owner) != 1:
        raise ValueError('Prepared DED37 attachment source ingress changed')
    body = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
