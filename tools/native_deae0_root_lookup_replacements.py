"""Bind the DEFF4 root lookup and preserve the original BCFB0 call."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'deff4'
ENTRY_LABEL = 'L_native_deae0_deff4'
JOIN = 'L_native_deae0_df022'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_root_lookup.hpp"\n'
DETAIL = 'halo2::native_deae0_root_lookup'
SPAN = re.compile(
    rf'^(?:{ENTRY_LABEL}:|(?:if\(s\.services\.instruction\)\{{s\.services\.instruction|s\.instruction_literal)'
    rf'\(0xdeff4u\);)[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdf022u\);))',
    re.M,
)
ORIGINAL = '9f56b89e27a31445f089791163206f444d542ffa7713cd7c02bbea69e7161052'
PREPARED = '7bfef4c1d843b3ef8b4d6d1cdfd896e0bd188f4e3b61434167878e981ee457b9'
RESUMES = ('deffb', 'df00a', 'df00d', 'df011', 'df018', 'df01c')
CHILD = 'dispatch(s,0xbcfb0u,0xdeff6u,false);'


def bound_stage(reference):
    push = 's.push(0xdeff6u,0xdeffbu);'
    if len(CALLBACK.findall(reference)) != 11 or reference.count(push) != 1:
        raise ValueError('Original DEFF4 root lookup sites changed')
    reference = reference.replace(push, 'halo2::native_two_bone_solve::push_word(s,0xdeff6u,0xdeffbu);')
    routes = [f'    case 0xdf022u: goto {JOIN};\n', '    case 0xdf4b1u: goto Ldf4b1;\n']
    for pc in RESUMES:
        label = f'L_deae0_root_lookup_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DEFF4 root lookup resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n'
            f'    switch ({DETAIL}::run(s, [&]() {{ {CHILD} }})) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DEFF4 root lookup continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DEFF4 root lookup changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DEFF4 root lookup changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'{JOIN}:') == 1:
        return output, [ENTRY]
    unbound = current[0].removeprefix(f'{ENTRY_LABEL}: ').removeprefix(f'{ENTRY_LABEL}:\n')
    marker = 's.instruction_literal(0xdf022u);'
    if (unbound != reference or INCLUDE in output or output.count(owner) != 1 or
            not owner[current.end():].startswith(marker) or owner.count(marker) != 1):
        raise ValueError('Prepared DEFF4 root lookup continuation changed')
    body = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
