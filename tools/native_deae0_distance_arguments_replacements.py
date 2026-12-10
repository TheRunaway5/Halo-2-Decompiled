"""Bind the original DF065 argument setup before E82A0."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df065'
ENTRY_LABEL = 'L_native_deae0_df065'
JOIN = 'L_native_deae0_df07f'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_distance_arguments.hpp"\n'
DETAIL = 'halo2::native_deae0_distance_arguments'
SPAN = re.compile(
    rf'^(?:{ENTRY_LABEL}:|(?:if\(s\.services\.instruction\)\{{s\.services\.instruction|s\.instruction_literal)'
    rf'\(0xdf065u\);)[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdf07fu\);))',
    re.M,
)
ORIGINAL = 'a4f1326a526bdff2591885eeca712d691d381cdec053cc9dd8890e51d896f82c'
PREPARED = 'bf4f3a7fb17e924a7e3c992460eb56b03c890e8773590b0b9191ae3d4a120b0b'
RESUMES = ('df06b', 'df070', 'df077', 'df07e')


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 7 or reference.count('s.push(') != 3:
        raise ValueError('Original DF065 distance arguments changed')
    reference = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    routes = [f'    case 0xdf07fu: goto {JOIN};\n']
    for pc in RESUMES:
        label = f'L_deae0_distance_arguments_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DF065 distance arguments resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n'
            f'    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DF065 distance arguments continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DF065 distance arguments changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DF065 distance arguments changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'{JOIN}:') == 1:
        return output, [ENTRY]
    unbound = current[0].removeprefix(f'{ENTRY_LABEL}: ').removeprefix(f'{ENTRY_LABEL}:\n')
    marker = 's.instruction_literal(0xdf07fu);'
    if (unbound != reference or INCLUDE in output or output.count(owner) != 1 or
            not owner[current.end():].startswith(marker) or owner.count(marker) != 1):
        raise ValueError('Prepared DF065 distance arguments continuation changed')
    body = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
