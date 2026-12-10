"""Bind the original DEC38 effect-mode selection in Live Support DEAE0."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'dec38'
ENTRY_LABEL = 'Ldec38'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_effect_mode.hpp"\n'
DETAIL = 'halo2::native_deae0_effect_mode'
SPAN = re.compile(r'^Ldec38:[\s\S]*?(?=^Ldec51:)', re.M)
ORIGINAL = 'e6f26417e56d736828c975fede6d47257fe0815b5d72c387c1fd6b49a6cb31be'
PREPARED = '7ea61ce052fbf35cf7adcb35ae15b02b2dfd9e8c2486694491eca716537c3d65'
RESUMES = ('dec40','dec4c')


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 5:
        raise ValueError('Original DEC38 effect mode sites changed')
    reference = reference.removeprefix('Ldec38: ')
    routes = ['    case 0xdec51u: goto Ldec51;\n', '    case 0xded37u: goto Lded37;\n']
    for pc in RESUMES:
        label = f'L_deae0_effect_mode_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DEC38 effect mode resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DEC38 effect mode continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DEC38 effect mode changed')
    outside = original[:phase.start()] + original[phase.end():]
    if outside.count('goto Ldec38;') != 1:
        raise ValueError('Canonical DEC38 effect mode ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DEC38 effect mode changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output or output.count(owner) != 1:
        raise ValueError('Prepared DEC38 effect mode ingress changed')
    body = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
