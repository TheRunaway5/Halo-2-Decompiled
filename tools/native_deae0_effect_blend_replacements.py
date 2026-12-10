"""Bind DED79 scaling around the original D3750 dispatch."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'ded79'
ENTRY_LABEL = 'Lded79'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_effect_blend.hpp"\n'
DETAIL = 'halo2::native_deae0_effect_blend'
SPAN = re.compile(r'^Lded79:[\s\S]*?(?=^Ldedad:)', re.M)
ORIGINAL = '8ce536561b890ff36bb134b203b806aaa0c78834ea5e4f75fd71a2dec612cd1b'
PREPARED = '8f8d5d70ddff6889539f9954f2a70284160277d236ccf38fd44649215929ec57'
RESUMES = ('ded85', 'ded8d', 'deda2')
CHILD = 'dispatch(s,0xd3750u,0xded80u,false);'


def bound_stage(reference):
    push = 's.push(0xded80u,0xded85u);'
    if len(CALLBACK.findall(reference)) != 11 or reference.count(push) != 1:
        raise ValueError('Original DED79 effect blend sites changed')
    reference = reference.removeprefix('Lded79: ').replace(
        push, 'halo2::native_two_bone_solve::push_word(s,0xded80u,0xded85u);')
    routes = ['    case 0xdedadu: goto Ldedad;\n']
    for pc in RESUMES:
        label = f'L_deae0_effect_blend_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DED79 effect blend resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n    switch ({DETAIL}::run(s, [&]() {{ {CHILD} }})) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DED79 effect blend continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DED79 effect blend changed')
    outside = original[:phase.start()] + original[phase.end():]
    if outside.count('goto Lded79;') != 2 or 'goto Ldeda4;' in outside:
        raise ValueError('Canonical DED79 effect blend ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DED79 effect blend changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output or output.count(owner) != 1:
        raise ValueError('Prepared DED79 effect blend ingress changed')
    body = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
