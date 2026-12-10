"""Bind the TU1.5 DF151 attachment record up to, and excluding, DF1CD."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df151'
JOIN = 'L_native_deae0_df1cd'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_attachment_record.hpp"\n'
DETAIL = 'halo2::native_deae0_attachment_record'
SPAN = re.compile(
    rf'^Ldf151:[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdf1cdu\);))', re.M,
)
ORIGINAL = '8d42efe2017b8fcf57a61753f790ccdf489f402eb1b01734f378fbd6eea5dfd2'
PREPARED = 'bb2acf14570649d049165da73b453b3ce8ef0e87685a36a2b96daa7efed47645'
SITES = ('df151', 'df159', 'df161', 'df165', 'df169', 'df16d', 'df175', 'df179', 'df17d',
         'df185', 'df18b', 'df191', 'df195', 'df19b', 'df19f', 'df1a1', 'df1a5', 'df1a8',
         'df1ac', 'df1af', 'df1b3', 'df1b7', 'df1bb', 'df1bf', 'df1c9')
RESUMES = ('df159', 'df161', 'df165', 'df169', 'df175', 'df185', 'df18b', 'df191',
           'df195', 'df19f', 'df1a1', 'df1a5', 'df1a8', 'df1ac', 'df1af', 'df1b3',
           'df1b7', 'df1c9')
NEXT = 's.instruction_literal(0xdf1cdu); s.push(0xdf1cdu,0xdf1d2u);run_11fa50(s);\n'


def bound_stage(reference):
    if digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared DF151 attachment record changed')
    body = reference.removeprefix('Ldf151: ').replace(
        '_mm_mul_ss(', 'halo2::native_tu15_leaves::ordered_mul_ss(').replace(
        '_mm_add_ss(', 'halo2::native_world_leaves_detail::ordered_add_ss(')
    routes = []
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_deae0_attachment_record_resume_{pc}'
        if body.count(marker) != 1:
            raise ValueError(f'Original DF151 attachment record resume changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return ('Ldf151:\n'
            f'    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n'
            f'    case 0xdf1cdu: goto {JOIN};\n'
            + ''.join(routes)
            + '    default: throw std::logic_error("Unexpected DF151 attachment record continuation");\n'
            '    }\n' + body)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if (not phase or not current or digest(phase[0]) != ORIGINAL or
            original.count('goto Ldf151;') != 1 or owner.count('\nLdf151:') != 1 or
            output.count(owner) != 1):
        raise ValueError('Canonical DF151 attachment record entry changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'{JOIN}:') == 1:
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output or not owner[current.end():].startswith(NEXT):
        raise ValueError('Prepared DF151 attachment record continuation changed')
    body = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
