"""Bind the original DF0CC attachment and definition lookup."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df0cc'
ENTRY_LABEL = 'Ldf0cc'
JOIN = 'L_native_deae0_df12f'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_attachment_lookup.hpp"\n'
DETAIL = 'halo2::native_deae0_attachment_lookup'
SPAN = re.compile(rf'^Ldf0cc:[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdf12fu\);))', re.M)
ORIGINAL = '1ca9d6edd2e7a3a27d6f43e0a22f8d5ebd2d71726a7256509c8c842f2fc0719a'
PREPARED = '4236a6f43862fb1389013825a76b18c36b2ce319c35994cb83bfc367b1d6fd29'
RESUMES = (
    'df0d1', 'df0d4', 'df0da', 'df0e8', 'df0fb', 'df102',
    'df10c', 'df110', 'df112', 'df117', 'df124', 'df12b',
)


def bound_stage(reference):
    shift = 's.flags.shift(s.reg(2,4,0),0x4u,4)'
    if len(CALLBACK.findall(reference)) != 23 or reference.count(shift) != 1:
        raise ValueError('Original DF0CC attachment lookup sites changed')
    reference = reference.removeprefix('Ldf0cc: ').replace(
        shift, 'halo2::native_mopp_aabb_abi_detail::shifted_immediate<4>(s,s.reg(2,4,0))')
    routes = [f'    case 0xdf12fu: goto {JOIN};\n', '    case 0xdf49fu: goto Ldf49f;\n']
    for pc in RESUMES:
        label = f'L_deae0_attachment_lookup_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DF0CC attachment lookup resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n'
            f'    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DF0CC attachment lookup continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DF0CC attachment lookup changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DF0CC attachment lookup changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'{JOIN}:') == 1:
        return output, [ENTRY]
    marker = 's.instruction_literal(0xdf12fu);'
    if (current[0] != reference or INCLUDE in output or output.count(owner) != 1 or
            not owner[current.end():].startswith(marker) or owner.count(marker) != 1):
        raise ValueError('Prepared DF0CC attachment lookup continuation changed')
    body = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
