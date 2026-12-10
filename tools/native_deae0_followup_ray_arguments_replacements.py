"""Bind TU1.5 DEAE0 follow-up ray arguments, excluding the DF31F call."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df304'
INGRESS = 'Ldf304'
JOIN = 'L_native_deae0_df31f'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_followup_ray_arguments.hpp"\n'
DETAIL = 'halo2::native_deae0_followup_ray_arguments'
SPAN = re.compile(
    rf'^{INGRESS}:[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdf31fu\);))', re.M,
)
ORIGINAL = '9d1dbba231ea3afafca62254be65c0d587a4677400fab19957828e0453bff621'
PREPARED = '35bca5de21006d4f86d35a5ae4d1452bde714739171c23dfa40e901da99d1553'
SITES = ('df304', 'df30b', 'df30c', 'df30e', 'df310', 'df314', 'df315', 'df319', 'df31a')
RESUMES = ('df30c', 'df30e', 'df310', 'df315', 'df31a')
NEXT = 's.instruction_literal(0xdf31fu); s.push(0xdf31fu,0xdf324u);run_16c620(s);\n'


def bound_stage(reference):
    if digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared DF304 follow-up ray arguments changed')
    body = reference.removeprefix(f'{INGRESS}: ').replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    routes = []
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_deae0_followup_ray_arguments_resume_{pc}'
        if body.count(marker) != 1:
            raise ValueError(f'Original DF304 follow-up ray arguments resume changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{INGRESS}:\n'
            f'    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n'
            f'    case 0xdf31fu: goto {JOIN};\n'
            + ''.join(routes)
            + '    default: throw std::logic_error("Unexpected DF304 follow-up ray arguments continuation");\n'
            '    }\n' + body)


def install(canonical, output):
    raw = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != ORIGINAL or
            owner.count(f'\n{INGRESS}:') != 1 or output.count(owner) != 1):
        raise ValueError('Canonical DF304 follow-up ray arguments changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'\n{JOIN}:') == 1:
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output or not owner[current.end():].startswith(NEXT):
        raise ValueError('Prepared DF304 follow-up ray arguments continuation changed')
    rewritten = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, rewritten, 1), [ENTRY]
