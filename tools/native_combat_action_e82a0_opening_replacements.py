"""Bind the authentic E82A0 Combat Action prologue through E82BA."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'e82a0'
JOIN = 'L_native_e82a0_e82bc'
INCLUDE = '#include "gameplay/units/native_tu15_e82a0_opening.hpp"\n'
DETAIL = 'halo2::native_e82a0_opening'
SPAN = re.compile(
    rf'(?<=^static void run_e82a0\(WorldState &s\) \{{\n)'
    rf'[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xe82bcu\);))', re.M,
)
ORIGINAL = 'ef23e2716d60d15fd804b364c46cc6cbebdc9ab21162c3a93e1070021bffb958'
PREPARED = 'fe8236237b3188328cd1f91c313661749f5b6f72ae16191d249235dc66e8d84f'
SITES = ('e82a0', 'e82a6', 'e82a7', 'e82a8', 'e82a9', 'e82aa', 'e82ac', 'e82b0', 'e82b1',
         'e82b5', 'e82b6', 'e82ba')
RESUMES = ('e82a7', 'e82a8', 'e82a9', 'e82aa', 'e82b1', 'e82b6')
NEXT = ('s.instruction_literal(0xe82bcu); {const auto target=0xe1b40u;'
        's.push(0xe82bcu,0xe82c1u);dispatch(s,target,0xe82bcu,false);}\n')
TRANSFORM_ENTRY = 'e82bc'
TRANSFORM_JOIN = 'L_native_e82a0_e82c1'
RAW_TRANSFORM = ('if(s.services.instruction){s.services.instruction(0xe82bcu);} '
                 '{const auto target=selected(0xe1b40u,s.image);'
                 's.push(0xe82bcu,selected(0xe82c1u,s.image));dispatch(s,target,0xe82bcu,false);}\n')
TRANSFORM = (f'{JOIN}:\n'
             f'    if ({DETAIL}::invoke_transform(s, [&] {{ dispatch(s,0xe1b40u,0xe82bcu,false); }}))\n'
             f'        goto {TRANSFORM_JOIN};\n'
             + NEXT.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,'))


def prepare(original):
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original)
    return re.sub(r'selected\((0x(?:c8|54|4c)u),s\.image\)', r'\1', reference)


def bound_stage(reference):
    if digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared E82A0 Combat Action prologue changed')
    body = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    routes = []
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_e82a0_opening_resume_{pc}'
        if body.count(marker) != 1:
            raise ValueError(f'Original E82A0 prologue resume changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n'
            f'    case 0xe82bcu: goto {JOIN};\n'
            + ''.join(routes)
            + '    default: throw std::logic_error("Unexpected E82A0 prologue continuation");\n'
            '    }\n' + body)


def install(canonical, output):
    raw = function(canonical, 'run_e82a0')
    owner = function(output, 'run_e82a0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if not original or not current or digest(original[0]) != ORIGINAL or output.count(owner) != 1:
        raise ValueError('Canonical E82A0 Combat Action prologue changed')
    reference = prepare(original[0])
    bound = bound_stage(reference)
    successor = owner[current.end():]
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'\n{JOIN}:') == 1:
        if successor.startswith((f'{JOIN}: ' + NEXT, f'{JOIN}:\n')):
            return output, [ENTRY]
    if current[0] != reference or INCLUDE in output or not successor.startswith(NEXT):
        raise ValueError('Prepared E82A0 original E1B40 call changed')
    rewritten = owner[:current.start()] + bound + f'{JOIN}: ' + successor
    return INCLUDE + output.replace(owner, rewritten, 1), [ENTRY]


def install_transform(canonical, output):
    raw = function(canonical, 'run_e82a0')
    owner = function(output, 'run_e82a0')
    if (raw.count('\n' + RAW_TRANSFORM) != 1 or output.count(owner) != 1 or output.count(INCLUDE) != 1
            or owner.count(f'\n{JOIN}:') != 1 or owner.count(f'\n{TRANSFORM_JOIN}:') != 1):
        raise ValueError('E82BC transform or Combat Action continuation changed')
    join = f'{TRANSFORM_JOIN}:\n'
    if owner.count(TRANSFORM + join) == 1:
        return output, [TRANSFORM_ENTRY]
    original = f'{JOIN}: ' + NEXT + join
    if owner.count(original) != 1:
        raise ValueError('Prepared E82BC transform or E82C1 native successor changed')
    return output.replace(owner, owner.replace(original, TRANSFORM + join, 1), 1), [TRANSFORM_ENTRY]
