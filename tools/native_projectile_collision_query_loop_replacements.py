"""Bind the TU1.5 FEA40 projectile collision query loop."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'fea40'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_collision_query_loop.hpp"\n'
DETAIL = 'halo2::native_projectile_collision_query_loop'
SPAN = re.compile(r'^Lfea40:[\s\S]*?(?=^Lfea79:)', re.M)
ORIGINAL = '3b465697f45097256485e57b9f2dd089c07289f6eb168ad00effec5d5ae75f4e'
PREPARED = 'ac4dbfba08b1d4d34ff8533801d1fea6c4543498925e6e528cd71f45a034fcbe'
RESUME_SITES = ('fea44', 'fea4a', 'fea52', 'fea58', 'fea59', 'fea5a', 'fea5b', 'fea6a', 'fea73')


def bound_stage(phase):
    if len(CALLBACK.findall(phase)) != 17:
        raise ValueError('Original projectile collision query instruction sites changed')
    phase = phase.removeprefix('Lfea40: ')
    for pc in ('fea51', 'fea58', 'fea59', 'fea5a', 'fea65'):
        old = f's.push(0x{pc}u,'
        if phase.count(old) != 1:
            raise ValueError(f'Projectile collision query stack store changed at {pc}')
        phase = phase.replace(old, f'halo2::native_two_bone_solve::push_word(s,0x{pc}u,', 1)
    routes = ['    case 0: break;\n', '    case 0xfea79u: goto Lfea79;\n']
    for pc in RESUME_SITES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_projectile_query_resume_{pc}'
        if phase.count(marker) != 1:
            raise ValueError(f'Projectile collision query resume site changed at {pc}')
        phase = phase.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (
        f'Lfea40:\n    switch ({DETAIL}::run(s, [](WorldState &state) {{ run_18c5b0(state); }})) {{\n'
        + ''.join(routes)
        + '    default: throw std::logic_error("Unexpected projectile collision query continuation");\n'
        + '    }\n' + phase
    )


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    prepared = function(output, 'run_fdeb0')
    phase = SPAN.search(original)
    current = SPAN.search(prepared)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical projectile collision query loop changed')
    outside = original[:phase.start()]+original[phase.end():]
    if outside.count('goto Lfea40;') != 1 or 'goto Lfea73;' in outside:
        raise ValueError('Canonical projectile collision query ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared projectile collision query source changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output or output.count(prepared) != 1:
        raise ValueError('Prepared projectile collision query loop changed')
    body = prepared[:current.start()]+bound+prepared[current.end():]
    return INCLUDE+output.replace(prepared, body, 1), [ENTRY]
