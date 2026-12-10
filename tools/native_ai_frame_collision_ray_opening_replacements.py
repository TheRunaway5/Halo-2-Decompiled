"""Bind the authenticated AI Frame collision-ray prologue."""

import re

from native_ai_frame_collision_ray_object_shape_replacements import (
    CANONICAL, MAP_CASE, PUBLIC_IMAGE, SELECTION,
)
from native_collision_ray_observed_replacements import INCLUDE
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


OWNER = '16c620'
ORIGINAL = 'cebd81d04757804740afdcc1671d7449312dca1295ad37a6867f744292e5bca0'
PREPARED = 'd9887f04eb3ab9488b343253f83f525467f73ee067dc5b684cf5c518425c4fa7'
CHILDREN = {
    '16b940': ('ae5afc8b400cd497e26e1442ab5153505d087409fbdd13f3d2d82c3333eb9f1d',
               '2863403edc601c75ad38123e002335111a0805661657a22eb1fe726d881ff852'),
    '1e68e0': ('10d8c91dbae8addd905842738a5adca19f870ac32c3f4a3e1b90c7eccaf28c61',
               '165437d81082406f9bb07f84d7fa107acfa1db53a3ecc9c5fc9d8e8acd50fd80'),
}
CALLS = (('16c69a', '16b940', '16c69f'), ('16c6dc', '1e68e0', '16c6e1'))
RESULT = 'L_native_ai_collision_ray_result'
RESUME = 's.instruction_literal(0x16c6e1u);'
COLLISION_INCLUDE = '#include "physics/runtime/native_tu15_collision_ray.hpp"\n'
IMAGE = 's.image == SourcePhysicsContactImage::TitleUpdate15'
OPENING = (f'    if ({IMAGE} && !s.active_mmx &&\n'
           '        !halo2::native_collision_ray_detail::reference_mode() &&\n'
           '        !halo2::native_collision_ray_detail::bypass()) {\n'
           '        halo2::native_tu15_observed_collision_ray_entry::begin(s,\n'
           '            [](auto &v) { run_16b940(v); }, [](auto &v) { run_1e68e0(v); });\n'
           f'        goto {RESULT};\n'
           '    }\n')
RAW_STAGE = re.compile(r'^if\(s\.services\.instruction\)\{s\.services\.instruction\(0x16c620u\);\}'
                       r'[\s\S]*?(?=^if\(s\.services\.instruction\)\{s\.services\.instruction\(0x16c6e1u\);\})', re.M)
PUSH = re.compile(r's\.push\((0x[0-9a-f]+u,[^\n;]+)\);')


def prepared(body):
    return ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', SELECTION.sub(r'\1', body))


def authenticate(canonical):
    owner = function(canonical, 'run_' + OWNER)
    match = RAW_STAGE.search(owner)
    selector = dict(MAP_CASE.findall(function(canonical, 'selected')))
    if not match or digest(owner) != CANONICAL or digest(match[0]) != ORIGINAL or not PUBLIC_IMAGE.search(canonical):
        raise ValueError('Canonical AI Frame collision-ray prologue changed')
    originals = {child: function(canonical, 'run_' + child) for child in CHILDREN}
    corpus = match[0] + ''.join(originals.values())
    if any(selector.get(operand) != operand for operand in SELECTION.findall(corpus)):
        raise ValueError('AI Frame collision-ray prologue or child operand is no longer TU1.5 identity')
    if any((digest(body), digest(prepared(body))) != CHILDREN[child] for child, body in originals.items()):
        raise ValueError('AI Frame collision-ray local child changed')
    return prepared(match[0])


def bound_stage(reference):
    if (digest(reference) != PREPARED or len(CALLBACK.findall(reference)) != 46 or
            any(reference.count(f's.push(0x{site}u,0x{resume}u);run_{child}(s);') != 1
                for site, child, resume in CALLS)):
        raise ValueError('Prepared AI Frame collision-ray prologue or its local call sites changed')
    def rollback_push(match):
        args = match[1]
        return f'if ({IMAGE}) {{ halo2::native_two_bone_solve::push_word(s,{args}); }} else {{ {match[0]} }}'

    rollback, count = PUSH.subn(rollback_push, reference)
    if count != 10:
        raise ValueError('AI Frame collision-ray prologue push count changed')
    return OPENING + rollback + f'{RESULT}:\n'


def install(canonical, output):
    reference = authenticate(canonical)
    bound = bound_stage(reference)
    owner = function(output, 'run_' + OWNER)
    if (output.count(owner) != 1 or any(digest(function(output, 'run_' + child)) != pin[1]
                                    for child, pin in CHILDREN.items())):
        raise ValueError('Prepared AI Frame collision-ray prologue child or owner changed')
    if (owner.count(bound) == owner.count(f'\n{RESULT}:') == owner.count(RESUME) == 1 and
            output.count(INCLUDE) == output.count(COLLISION_INCLUDE) == 1):
        return output, [OWNER]
    if owner.count(reference + RESUME) != 1 or RESULT in owner or any(output.count(line)>1 for line in (INCLUDE, COLLISION_INCLUDE)):
        raise ValueError('Prepared AI Frame collision-ray prologue continuation changed')
    includes = ''.join(line for line in (COLLISION_INCLUDE, INCLUDE) if line not in output)
    replacement = owner.replace(reference + RESUME, bound + RESUME, 1)
    return includes + output.replace(owner, replacement, 1), [OWNER]
