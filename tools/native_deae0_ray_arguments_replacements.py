"""Bind TU1.5 DEAE0 ray assembly without moving the genuine ray cast call."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df232'
INGRESS = 'L_native_deae0_df232'
JOIN = 'L_native_deae0_df285'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_ray_arguments.hpp"\n'
DETAIL = 'halo2::native_deae0_ray_arguments'
SPAN = re.compile(
    rf'^(?:{INGRESS}:|if\(s\.services\.instruction\)\{{s\.services\.instruction\(0xdf232u\);\}})'
    rf'[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdf285u\);))', re.M,
)
ORIGINAL = '9d4b1a3b5e12d349ff88a1236eafd7d02ffbf49dd5974c4cd96762d890422a6c'
PREPARED = 'bc2eb615e23fa62c147a94d4c47f6a257775832b592b674e3ed0be5c1ac03b3d'
SITES = ('df232', 'df23a', 'df240', 'df247', 'df248', 'df24a', 'df24e', 'df254', 'df25a',
         'df25c', 'df260', 'df264', 'df265', 'df269', 'df26f', 'df275', 'df276', 'df27a', 'df27f')
RESUMES = ('df23a', 'df240', 'df248', 'df24a', 'df254', 'df25a', 'df25c', 'df265', 'df26f', 'df275',
           'df276', 'df27f')
NEXT = 's.instruction_literal(0xdf285u); s.push(0xdf285u,0xdf28au);run_16c620(s);\n'


def bound_stage(reference):
    if digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared DF232 ray arguments changed')
    body = reference.replace('_mm_mul_ss(', 'halo2::native_tu15_leaves::ordered_mul_ss(')
    body = body.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    routes = []
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_deae0_ray_arguments_resume_{pc}'
        if body.count(marker) != 1:
            raise ValueError(f'Original DF232 ray arguments resume changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{INGRESS}:\n'
            f'    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n'
            f'    case 0xdf285u: goto {JOIN};\n'
            + ''.join(routes)
            + '    default: throw std::logic_error("Unexpected DF232 ray arguments continuation");\n'
            '    }\n' + body)


def install(canonical, output):
    raw = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != ORIGINAL or
            owner.count(f'\n{INGRESS}:') != 1 or output.count(owner) != 1):
        raise ValueError('Canonical DF232 ray arguments changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'\n{JOIN}:') == 1:
        return output, [ENTRY]
    if (current[0] != f'{INGRESS}: ' + reference or INCLUDE in output or
            not owner[current.end():].startswith(NEXT)):
        raise ValueError('Prepared DF232 ray arguments continuation changed')
    rewritten = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, rewritten, 1), [ENTRY]
