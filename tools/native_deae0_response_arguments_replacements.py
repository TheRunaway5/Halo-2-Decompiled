"""Bind the original DEE78 response arguments before the 1EDE60 call."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'dee78'
ENTRY_LABEL = 'L_native_deae0_dee78'
JOIN = 'L_native_deae0_deec5'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_response_arguments.hpp"\n'
DETAIL = 'halo2::native_deae0_response_arguments'
SPAN = re.compile(
    rf'^(?:{ENTRY_LABEL}:|(?:if\(s\.services\.instruction\)\{{s\.services\.instruction|s\.instruction_literal)'
    rf'\(0xdee78u\);)[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdeec5u\);))',
    re.M,
)
ORIGINAL = 'faa85652745bff1aea818b2d74627515f3686f555c4ace3b7667878958b3f75f'
PREPARED = '4007b4c351b770c8fe4ba61d846f1aa21e3df0931ca7e4e100625cdd0673c9ee'
RESUMES = (
    'dee7f', 'dee85', 'dee92', 'dee99', 'dee9a', 'dee9e', 'dee9f', 'deea3', 'deea4',
    'deea8', 'deea9', 'deeaf', 'deeb0', 'deeb2', 'deeb9', 'deeba', 'deec1',
)


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 23 or reference.count('s.push(') != 9:
        raise ValueError('Original DEE78 response argument sites changed')
    reference = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    routes = [f'    case 0xdeec5u: goto {JOIN};\n']
    for pc in RESUMES:
        label = f'L_deae0_response_arguments_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DEE78 response argument resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n'
            f'    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DEE78 response arguments continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DEE78 response arguments changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DEE78 response arguments changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'{JOIN}:') == 1:
        return output, [ENTRY]
    call = 's.instruction_literal(0xdeec5u); s.push(0xdeec5u,0xdeecau);run_1ede60(s);\n'
    if (current[0] != reference or INCLUDE in output or output.count(owner) != 1 or
            not owner[current.end():].startswith(call) or owner.count(call) != 1):
        raise ValueError('Prepared DEE78 response argument continuation changed')
    body = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
