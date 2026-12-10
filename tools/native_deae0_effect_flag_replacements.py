"""Bind both original entries of the DEAE0 effect-flag write."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRIES = ('decb8', 'decbf')
INCLUDE = '#include "physics/runtime/native_tu15_deae0_effect_flag.hpp"\n'
DETAIL = 'halo2::native_deae0_effect_flag'
JOIN = 'L_native_deae0_decd1'
SPAN = re.compile(rf'^Ldecb8:[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdecd1u\);))', re.M)
ORIGINAL = '70fc0738a6ba316d3a393812a5cd076db84377f18bcef0b6b4a5a436a075e087'
PREPARED = '1b791e3229a63b93c9bd6a9192efd72b1f94dfb096d1d325ad6aa429443d607d'
RESUMES = ('decbf', 'decc5', 'deccf')


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 6:
        raise ValueError('Original DEAE0 effect flag sites changed')
    routes = [f'    case 0xdecd1u: goto {JOIN};\n', '    case 0xded37u: goto Lded37;\n']
    for pc in RESUMES:
        label = f'L_deae0_effect_flag_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DEAE0 effect flag resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    for pc, refresh in zip(ENTRIES, ('true', 'false'), strict=True):
        marker = f'L{pc}: '
        if reference.count(marker) != 1:
            raise ValueError(f'DEAE0 effect flag entry changed at {pc}')
        hook = (f'L{pc}:\n    switch ({DETAIL}::run(s, {refresh})) {{\n'
                '    case 0: break;\n' + ''.join(routes) +
                '    default: throw std::logic_error("Unexpected DEAE0 effect flag continuation");\n'
                '    }\n')
        reference = reference.replace(marker, hook, 1)
    return reference


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if (not phase or not current or digest(phase[0]) != ORIGINAL or
            original.count('goto Ldecb8;') != 3 or original.count('goto Ldecbf;') != 1):
        raise ValueError('Canonical DEAE0 effect flag changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DEAE0 effect flag changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'{JOIN}:') == 1:
        return output, list(ENTRIES)
    marker = 's.instruction_literal(0xdecd1u);'
    if (current[0] != reference or INCLUDE in output or output.count(owner) != 1 or
            not owner[current.end():].startswith(marker) or owner.count(marker) != 1):
        raise ValueError('Prepared DEAE0 effect flag continuation changed')
    body = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), list(ENTRIES)
