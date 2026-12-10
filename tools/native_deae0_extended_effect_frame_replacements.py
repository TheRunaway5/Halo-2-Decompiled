"""Bind the original DEF9A extended effect frame setup."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'def9a'
ENTRY_LABEL = 'Ldef9a'
JOIN = 'L_native_deae0_deff4'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_extended_effect_frame.hpp"\n'
DETAIL = 'halo2::native_deae0_extended_effect_frame'
SPAN = re.compile(rf'^Ldef9a:[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdeff4u\);))', re.M)
ORIGINAL = 'bd6b0be09d9473eac7b92f94f0a40bad5536fa40dde8d16ac7778e4a780c84c8'
PREPARED = '9121482585857d2249433b241c79cc974b5f6f03407ec585c093953879ee1850'
RESUMES = (
    'def9e', 'defa2', 'defa8', 'defac', 'defb2', 'defbf', 'defc8', 'defca',
    'defd1', 'defd4', 'defd7', 'defdc', 'defe2', 'defe6', 'defea', 'defee',
)


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 20:
        raise ValueError('Original DEF9A extended effect frame changed')
    reference = reference.removeprefix('Ldef9a: ')
    routes = [f'    case 0xdeff4u: goto {JOIN};\n', '    case 0xdf4b1u: goto Ldf4b1;\n']
    for pc in RESUMES:
        label = f'L_deae0_extended_effect_frame_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DEF9A extended effect frame resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DEF9A extended effect frame continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DEF9A extended effect frame changed')
    if 'case 0xdef9au:goto Ldef9a;' not in original[:phase.start()] or original.count('goto Ldef9a;') != 1:
        raise ValueError('Canonical DEF9A extended effect frame ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DEF9A extended effect frame changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'{JOIN}:') == 1:
        return output, [ENTRY]
    marker = 's.instruction_literal(0xdeff4u);'
    if (current[0] != reference or INCLUDE in output or output.count(owner) != 1 or
            not owner[current.end():].startswith(marker) or owner.count(marker) != 1):
        raise ValueError('Prepared DEF9A extended effect frame continuation changed')
    body = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
