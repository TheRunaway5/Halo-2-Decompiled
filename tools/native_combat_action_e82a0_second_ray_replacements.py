"""Bind the original second ray arguments, call, and hit/miss test."""

import re

import native_combat_action_e82a0_ray_result_replacements as first_ray
from native_combat_action_e82a0_ray_setup_replacements import ORIGINAL_SITE
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRIES = ('e84ca', 'e84e2')
INGRESS = first_ray.EXIT
CAST = 'L_native_e82a0_e84e2'
HIT = 'L_native_e82a0_e84ef'
MISS = 'Le85db'
INCLUDE = '#include "gameplay/units/native_tu15_e82a0_second_ray.hpp"\n'
DETAIL = 'halo2::native_e82a0_second_ray'
ORIGINAL = ('5fa6ebdd277d4d76a6ae3108f9e1e6a3b7245ba195dd699d6bb7a16dea54f0cb',
            'db0a6872c9b0c6be411fbf178578d12a7ba331c4057702edf25a995447756600')
PREPARED = ('7e5de4f52915d0f17426073df37a2a1c257bbde3ad0d8055d0380895429c2de3',
            '690f06a2b03f477b6f0b73e6b5d4a53daf9b9a4118f585abee1760e70069e66b')
SPAN = re.compile(
    rf'^{INGRESS}:[\s\S]*?(?=^(?:{HIT}:|{ORIGINAL_SITE}\(0xe84efu\);|s\.instruction_literal\(0xe84efu\);))',
    re.M,
)
ARGUMENT_SITES = ('e84ca', 'e84ce', 'e84cf', 'e84d1', 'e84d3', 'e84d7', 'e84d8', 'e84dc', 'e84dd')
CAST_SITES = ('e84e2', 'e84e7', 'e84e9')
SITES = ARGUMENT_SITES + CAST_SITES
RESUMES = ('e84cf', 'e84d1', 'e84d3', 'e84d8', 'e84dd')
CALLBACK_BODY = ('{const auto target=0x16c620u;s.push(0xe84e2u,0xe84e7u);dispatch(s,target,0xe84e2u,false);}')
NEXT = 's.instruction_literal(0xe84efu); s.xmm[1]=_mm_set_ss(f(r(s.memory,(0x34u+s.gp[4]),4)));\n'


def prepare(raw):
    statements = raw.splitlines(keepends=True)
    parts = (''.join(statements[:len(ARGUMENT_SITES)]), ''.join(statements[len(ARGUMENT_SITES):]))
    if tuple(map(digest, parts)) != ORIGINAL:
        raise ValueError('Canonical E84CA second ray arguments or call changed')
    references = tuple(re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1',
                              ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', part)) for part in parts)
    if tuple(map(digest, references)) != PREPARED:
        raise ValueError('Prepared E84CA second ray arguments or call changed')
    return references


def bound_stages(references):
    arguments, cast = references
    if (not arguments.startswith(f'{INGRESS}: ') or tuple(CALLBACK.findall(arguments)) != ARGUMENT_SITES
            or arguments.count('s.push(') != 6 or tuple(CALLBACK.findall(cast)) != CAST_SITES
            or cast.count(CALLBACK_BODY) != 1 or cast.count(f'goto {MISS};') != 1):
        raise ValueError('Prepared E84CA second ray argument order, child or branch changed')
    arguments = arguments.removeprefix(f'{INGRESS}: ').replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    cast = cast.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    resumes = []
    for pc in RESUMES:
        marker = f's.instruction_literal(0x{pc}u);'
        label = f'L_e82a0_second_ray_resume_{pc}'
        if arguments.count(marker) != 1:
            raise ValueError(f'Prepared E84CA second ray resume changed at {pc}')
        arguments = arguments.replace(marker, f'{label}: {marker}', 1)
        resumes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{INGRESS}:\n'
            f'    switch ({DETAIL}::arguments(s)) {{\n'
            '    case 0: break;\n'
            f'    case 0xe84e2u: goto {CAST};\n'
            + ''.join(resumes)
            + '    default: throw std::logic_error("Unexpected E84CA second ray continuation");\n'
            '    }\n' + arguments,
            f'{CAST}:\n'
            f'    switch ({DETAIL}::cast_second_ray(s, [&] {{ dispatch(s,0x16c620u,0xe84e2u,false); }})) {{\n'
            '    case 0: break;\n'
            f'    case 0xe84efu: goto {HIT};\n'
            f'    case 0xe85dbu: goto {MISS};\n'
            '    default: throw std::logic_error("Unexpected E84E2 second ray continuation");\n'
            '    }\n' + cast)


def install(canonical, output):
    raw = function(canonical, 'run_e82a0')
    owner = function(output, 'run_e82a0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or output.count(owner) != 1 or owner.count(f'\n{INGRESS}:') != 1
            or owner.count(f'\n{MISS}:') != 1 or raw.count(f'goto {INGRESS};') != 1):
        raise ValueError('Canonical E84CA second ray owner changed')
    references = prepare(original[0])
    bound = ''.join(bound_stages(references))
    after = owner[current.end():]
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'\n{HIT}:') == 1:
        if after.startswith((f'{HIT}: ' + NEXT, f'{HIT}:\n')):
            return output, list(ENTRIES)
    if current[0] != ''.join(references) or INCLUDE in output or not after.startswith(NEXT):
        raise ValueError('Prepared E84CA second ray phase or legacy continuation changed')
    return INCLUDE + output.replace(owner, owner[:current.start()] + bound + f'{HIT}: ' + after, 1), list(ENTRIES)
