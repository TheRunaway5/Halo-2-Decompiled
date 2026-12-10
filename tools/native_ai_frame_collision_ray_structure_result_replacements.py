"""Bind the AI Frame collision-ray BSP result after its original query."""

import re

from native_ai_frame_collision_ray_opening_replacements import (
    CANONICAL, COLLISION_INCLUDE, IMAGE, INCLUDE, MAP_CASE, OWNER, PUBLIC_IMAGE,
    RESULT, SELECTION, digest, function, prepared,
)
from native_collision_ray_observed_replacements import OBSERVED_STRUCTURE
from native_projectile_timer_fdf59_replacements import CALLBACK


ENTRY = '16c6e1'
ORIGINAL = 'e41b62af4d5c8cdd0d121c69b07b624f5b92504b4b40f484b97798e277ccfd24'
PREPARED = '167dc23ec491151a5d2bcefaf88752564097fdfc1507da759265720aeda5749a'
RAW = re.compile(r'^if\(s\.services\.instruction\)\{s\.services\.instruction\(0x16c6e1u\);\}'
                 r'[\s\S]*?(?=^L16c7c1:)', re.M)
INGRESS = f'{RESULT}:\n'
LIVE_GUARD = 'if (!halo2::native_collision_ray_detail::reference_mode() &&'
AI_GUARD = f'if ({IMAGE} && !s.active_mmx &&\n        !halo2::native_collision_ray_detail::reference_mode() &&'


def authenticate(canonical):
    owner = function(canonical, 'run_' + OWNER)
    span = RAW.search(owner)
    if digest(owner) != CANONICAL or not span or digest(span[0]) != ORIGINAL or not PUBLIC_IMAGE.search(canonical):
        raise ValueError('Canonical AI Frame BSP result changed')
    operands = dict(MAP_CASE.findall(function(canonical, 'selected')))
    if any(operands.get(key) != key for key in SELECTION.findall(span[0])):
        raise ValueError('AI Frame BSP result no longer selects TU1.5 identity operands')
    return prepared(span[0])


def bound_stage(reference):
    if digest(reference) != PREPARED or len(CALLBACK.findall(reference)) != 62 or OBSERVED_STRUCTURE.count(LIVE_GUARD) != 1:
        raise ValueError('Prepared AI Frame BSP result or shared native branch changed')
    return INGRESS + OBSERVED_STRUCTURE.replace(LIVE_GUARD, AI_GUARD, 1) + reference


def install(canonical, output):
    reference = authenticate(canonical)
    bound = bound_stage(reference)
    owner = function(output, 'run_' + OWNER)
    if (output.count(owner) != 1 or output.count(INCLUDE) != 1 or output.count(COLLISION_INCLUDE) != 1 or
            any(owner.count(f'\n{label}:') != 1 for label in (RESULT, 'L16c7c1', 'L16c7c4'))):
        raise ValueError('Prepared AI Frame BSP result lost an authenticated join')
    if owner.count(bound + 'L16c7c1:') == 1:
        return output, [ENTRY]
    old = INGRESS + reference + 'L16c7c1:'
    if owner.count(old) != 1:
        raise ValueError('Prepared AI Frame BSP result or its original fallthrough changed')
    changed = owner.replace(old, bound + 'L16c7c1:', 1)
    return output.replace(owner, changed, 1), [ENTRY]
