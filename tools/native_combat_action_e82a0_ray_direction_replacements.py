"""Bind the TU1.5 Combat Action ray direction and normalization."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


OWNER = 'e82a0'
ENTRY = 'e86b3'
ORIGINAL_OWNER = '6dc2839fbcbc6c7d31708dcac54d7be4e5b2e8a56c8c654547b3fb11cc0f94d9'
ORIGINAL = '2224177fdbd279807fe1399bc84199387c19426e55ceb87d9121d9ce177c44bf'
PREPARED = '3a6bac6cefc52ff14243feec7b1f86902859c95fe27dacae04f83f462dcb0195'
INGRESS = 'Le86b3'
VECTOR = 'Le86e9'
JOIN = 'Le8787'
INCLUDE = '#include "gameplay/units/native_tu15_e82a0_ray_direction.hpp"\n'
SPAN = re.compile(rf'^{INGRESS}:[\s\S]*?(?=^{JOIN}:)', re.M)
SELECTED = re.compile(r'selected\((0x[0-9a-f]+u),s\.image\)')
MAP_CASE = re.compile(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);')
HOOK = (f'{INGRESS}:\n'
        '    switch (halo2::native_e82a0_ray_direction::run(s)) {\n'
        '    case halo2::native_e82a0_ray_direction::Continuation::original: break;\n'
        f'    case halo2::native_e82a0_ray_direction::Continuation::vector: goto {VECTOR};\n'
        f'    case halo2::native_e82a0_ray_direction::Continuation::complete: goto {JOIN};\n'
        '    }\n')


def authenticate(canonical):
    owner = function(canonical, 'run_' + OWNER)
    source = SPAN.search(owner)
    if digest(owner) != ORIGINAL_OWNER or not source or digest(source[0]) != ORIGINAL or owner.count(f'goto {INGRESS};') != 1:
        raise ValueError('Canonical Combat Action E86B3 ray direction changed')
    cases = dict(MAP_CASE.findall(function(canonical, 'selected')))
    if any(cases.get(key) != key for key in SELECTED.findall(source[0])):
        raise ValueError('Combat Action E86B3 TU1.5 operand selection changed')
    return ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', SELECTED.sub(r'\1', source[0]))


def bound_stage(reference):
    if (digest(reference) != PREPARED or len(CALLBACK.findall(reference)) != 52 or
            reference.count(f'\n{VECTOR}:') != 1 or reference.count(f'goto {JOIN};') != 1):
        raise ValueError('Prepared Combat Action E86B3 direction or its successors changed')
    return HOOK + reference.removeprefix(f'{INGRESS}: ')


def install(canonical, output):
    reference = authenticate(canonical)
    bound = bound_stage(reference)
    owner = function(output, 'run_' + OWNER)
    span = SPAN.search(owner)
    if (not span or output.count(owner) != 1 or
            any(owner.count(f'\n{label}:') != 1 for label in (INGRESS,VECTOR,JOIN))):
        raise ValueError('Prepared Combat Action E86B3 lost a stable boundary')
    if span[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if span[0] != reference or INCLUDE in output:
        raise ValueError('Prepared Combat Action E86B3 direction changed')
    new_owner = owner[:span.start()] + bound + owner[span.end():]
    return INCLUDE + output.replace(owner, new_owner, 1), [ENTRY]
