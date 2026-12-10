"""Bind DF022 origin/velocity arguments and their two original direct calls."""

import re

from native_deae0_root_lookup_replacements import JOIN as ENTRY_LABEL
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df022'
JOIN = 'L_native_deae0_df03d'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_origin_velocity.hpp"\n'
DETAIL = 'halo2::native_deae0_origin_velocity'
SPAN = re.compile(
    rf'^(?:{ENTRY_LABEL}:|(?:if\(s\.services\.instruction\)\{{s\.services\.instruction|s\.instruction_literal)'
    rf'\(0xdf022u\);)[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdf03du\);))',
    re.M,
)
ORIGINAL = '1650ad4abb199ea229a18dbb7480af9df1f5a34a8c5fc9798f30748b43bc7e2a'
PREPARED = '8d7a0bedd712b8f411f09562bb4ef5a616df50ce2709294e86227c63df6cc6f3'
SITES = ('df022', 'df029', 'df02b', 'df030', 'df032', 'df036', 'df038')
CALLS = (('df02b', 'bbe00', 'df030'), ('df038', 'bc200', 'df03d'))
RESUMES = ('df030', 'df032')


def bound_stage(reference):
    if (tuple(CALLBACK.findall(reference)) != SITES or reference.count('s.push(') != 3 or
            any(reference.count(f's.push(0x{site}u,0x{resume}u);run_{child}(s);') != 1
                for site, child, resume in CALLS)):
        raise ValueError('Original DF022 origin/velocity calls changed')
    body = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    routes = [f'    case 0xdf03du: goto {JOIN};\n']
    for pc in RESUMES:
        label = f'L_deae0_origin_velocity_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError(f'Original DF022 origin/velocity resume changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n'
            f'    switch ({DETAIL}::run(s, [&]() {{ run_bbe00(s); }}, [&]() {{ run_bc200(s); }})) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DF022 origin/velocity continuation");\n'
            '    }\n' + body)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DF022 origin/velocity stage changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DF022 origin/velocity stage changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'{JOIN}:') == 1:
        return output, [ENTRY]
    suffix = owner[current.end():]
    marker = 's.instruction_literal(0xdf03du);'
    if (current[0] != f'{ENTRY_LABEL}: '+reference or INCLUDE in output or output.count(owner) != 1 or
            not suffix.startswith(marker) or owner.count(marker) != 1):
        raise ValueError('Prepared DF022 origin/velocity ingress or continuation changed')
    body = owner[:current.start()] + bound + f'{JOIN}: ' + suffix
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
