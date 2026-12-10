"""Bind the TU1.5 DEAE0 table branch through its E7F30 dispatch."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df571'
JOIN = 'L_native_deae0_df58e'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_final_transform_arguments.hpp"\n'
DETAIL = 'halo2::native_deae0_final_transform_arguments'
SPAN = re.compile(
    rf'^Ldf571:[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdf58eu\);))', re.M,
)
ORIGINAL = '05621ae3dfd1e5de1fbbf2bd12d8fbe42d6ded10d9697eb3fe43d90f52813fd1'
PREPARED = 'c4cd442f6a63e18a581e07f3ff4bf027e533a95e1d16fda50e1f7d5492edf08c'
SITES = ('df571', 'df578', 'df57f', 'df581', 'df585', 'df589')
RESUMES = ('df578', 'df57f')
NEXT = 's.instruction_literal(0xdf58eu); s.set(1,r(s.memory,(0xa8u+s.gp[4]),4),4,0);\n'


def bound_stage(reference):
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES or
            reference.count('target=0xe7f30u;s.push(0xdf589u,0xdf58eu);dispatch(s,target,0xdf589u,false);') != 1):
        raise ValueError('Prepared DF571 effect transform setup changed')
    body = reference.removeprefix('Ldf571: ').replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    routes = []
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_deae0_final_transform_arguments_resume_{pc}'
        if body.count(marker) != 1:
            raise ValueError(f'Original DF571 effect setup resume changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return ('Ldf571:\n'
            f'    switch ({DETAIL}::run(s, [&](auto target, auto site, bool tail) {{\n'
            '        dispatch(s,target,site,tail);\n'
            '    })) {\n'
            '    case 0: break;\n'
            f'    case 0xdf58eu: goto {JOIN};\n'
            + ''.join(routes)
            + '    default: throw std::logic_error("Unexpected DF571 effect transform continuation");\n'
            '    }\n' + body)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if (not phase or not current or digest(phase[0]) != ORIGINAL or
            original.count('goto Ldf571;') != 1 or 'case 0xdf571u:goto Ldf571;' not in original[:phase.start()] or
            owner.count('\nLdf571:') != 1 or output.count(owner) != 1):
        raise ValueError('Canonical DF571 effect transform table branch changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'{JOIN}:') == 1:
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output or not owner[current.end():].startswith(NEXT):
        raise ValueError('Prepared DF571 effect transform continuation changed')
    body = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
