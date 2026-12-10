"""Bind the original DEED5 argument setup before the 1EE3D0 call."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'deed5'
ENTRY_LABEL = 'Ldeed5'
JOIN = 'L_native_deae0_def2f'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_effect_dispatch_arguments.hpp"\n'
DETAIL = 'halo2::native_deae0_effect_dispatch_arguments'
SPAN = re.compile(rf'^Ldeed5:[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdef2fu\);))', re.M)
ORIGINAL = '0e0336cfb4ba9b832b74495211c3105bd238df37de37ac0ab90cfb20911608ad'
PREPARED = 'f4b23f0757995074f4ef1940a5a53949bfdf7f730da7164bfb6e05b3ad9ce0dd'
RESUMES = (
    'deedb', 'deee0', 'deee6', 'deeea', 'deef2', 'deefa', 'deefe', 'def05',
    'def08', 'def10', 'def20', 'def25', 'def26', 'def2d',
)


def bound_stage(reference):
    shift = 's.flags.right(s.reg(1,1,0),0x7u,1,false)'
    if len(CALLBACK.findall(reference)) != 22 or reference.count('s.push(') != 4 or reference.count(shift) != 1:
        raise ValueError('Original DEED5 effect dispatch arguments changed')
    reference = reference.removeprefix('Ldeed5: ').replace(shift, f'{DETAIL}::shift_flag_byte(s)').replace(
        's.push(', 'halo2::native_two_bone_solve::push_word(s,')
    routes = [f'    case 0xdef2fu: goto {JOIN};\n']
    for pc in RESUMES:
        label = f'L_deae0_effect_dispatch_arguments_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DEED5 effect dispatch arguments resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n    switch ({DETAIL}::run(s)) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DEED5 effect dispatch arguments continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DEED5 effect dispatch arguments changed')
    if 'case 0xdeed5u:goto Ldeed5;' not in original[:phase.start()] or original.count('goto Ldeed5;') != 1:
        raise ValueError('Canonical DEED5 effect dispatch arguments ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DEED5 effect dispatch arguments changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'{JOIN}:') == 1:
        return output, [ENTRY]
    marker = 's.instruction_literal(0xdef2fu); s.push(0xdef2fu,0xdef34u);run_1ee3d0(s);\n'
    if (current[0] != reference or INCLUDE in output or output.count(owner) != 1 or
            not owner[current.end():].startswith(marker) or owner.count(marker) != 1):
        raise ValueError('Prepared DEED5 effect dispatch arguments continuation changed')
    body = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
