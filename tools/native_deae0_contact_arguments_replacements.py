"""Bind the original DF03D argument setup before 1864E0."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df03d'
ENTRY_LABEL = 'L_native_deae0_df03d'
JOIN = 'L_native_deae0_df05c'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_contact_arguments.hpp"\n'
DETAIL = 'halo2::native_deae0_contact_arguments'
SPAN = re.compile(
    rf'^(?:{ENTRY_LABEL}:|(?:if\(s\.services\.instruction\)\{{s\.services\.instruction|s\.instruction_literal)'
    rf'\(0xdf03du\);)[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdf05cu\);))',
    re.M,
)
ORIGINAL = 'f1e37062fb2618893a2ba5b2ac3476d56637301931c11edc97a40c4b69ffe5cb'
PREPARED = 'b8390dd2a37561af355cf4a6751b579e9ec5bfabc6c55c83f2b2f72f3a023e1d'
RESUMES = ('df042', 'df046', 'df04b', 'df051', 'df056')


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 9 or reference.count('s.push(') != 3:
        raise ValueError('Original DF03D contact arguments changed')
    reference = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    routes = [f'    case 0xdf05cu: goto {JOIN};\n']
    for pc in RESUMES:
        label = f'L_deae0_contact_arguments_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DF03D contact arguments resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n'
            f'    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DF03D contact arguments continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DF03D contact arguments changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DF03D contact arguments changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'{JOIN}:') == 1:
        return output, [ENTRY]
    unbound = current[0].removeprefix(f'{ENTRY_LABEL}: ').removeprefix(f'{ENTRY_LABEL}:\n')
    marker = 's.instruction_literal(0xdf05cu);'
    if (unbound != reference or INCLUDE in output or output.count(owner) != 1 or
            not owner[current.end():].startswith(marker) or owner.count(marker) != 1):
        raise ValueError('Prepared DF03D contact arguments continuation changed')
    body = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
