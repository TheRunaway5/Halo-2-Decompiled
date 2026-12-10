"""Bind the original DEDAD effect arguments before the E65A0 call."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'dedad'
ENTRY_LABEL = 'Ldedad'
JOIN = 'L_native_deae0_dee73'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_effect_arguments.hpp"\n'
DETAIL = 'halo2::native_deae0_effect_arguments'
SPAN = re.compile(rf'^Ldedad:[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdee73u\);))', re.M)
ORIGINAL = '68df23611ff2f4693acce1c62aa4c45be286a849ed24ab22d81cfcc716994556'
PREPARED = 'f22a77a32ebb6a5ecc7c579c90e476d1257d6a6b3f0b349b545e7040435841d9'
RESUMES = (
    'dedb0', 'dedc1', 'dedcd', 'dedcf', 'dedd5', 'deddc', 'dede3', 'dedf4', 'dedf8', 'dedff',
    'dee01', 'dee08', 'dee09', 'dee18', 'dee1c', 'dee21', 'dee29', 'dee30', 'dee34', 'dee38',
    'dee3f', 'dee47', 'dee4e', 'dee55', 'dee56', 'dee5d', 'dee5e', 'dee64', 'dee70', 'dee71',
)


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 54 or reference.count('s.push(') != 12:
        raise ValueError('Original DEDAD effect arguments sites changed')
    reference = reference.removeprefix('Ldedad: ').replace(
        's.push(', 'halo2::native_two_bone_solve::push_word(s,')
    routes = [f'    case 0xdee73u: goto {JOIN};\n', '    case 0xdedc8u: goto Ldedc8;\n']
    for pc in RESUMES:
        label = f'L_deae0_effect_arguments_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DEDAD effect arguments resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DEDAD effect arguments continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DEDAD effect arguments changed')
    outside = original[:phase.start()] + original[phase.end():]
    if outside.count('goto Ldedad;') != 1 or re.search(r'goto Ldedc[38];', outside):
        raise ValueError('Canonical DEDAD effect arguments ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DEDAD effect arguments changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'{JOIN}:') == 1:
        return output, [ENTRY]
    marker = 's.instruction_literal(0xdee73u);'
    if (current[0] != reference or INCLUDE in output or output.count(owner) != 1 or
            not owner[current.end():].startswith(marker) or owner.count(marker) != 1):
        raise ValueError('Prepared DEDAD effect arguments continuation changed')
    body = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
