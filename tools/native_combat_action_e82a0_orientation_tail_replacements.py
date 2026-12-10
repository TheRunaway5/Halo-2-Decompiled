"""Bind the final two angles and RET12 in Combat Action E82A0."""

import re

from native_combat_action_e82a0_ray_direction_replacements import (
    MAP_CASE, ORIGINAL_OWNER, OWNER, SELECTED, digest, function,
)
from native_combat_action_e82a0_result_publication_replacements import JOIN
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'e87fe'
ORIGINAL = '518e54ce90fb82e7f300c8ec003d43cf1fb496823592d2d237c1e456c3eaea3a'
PREPARED = '95c365ec2e4c1499c67fdf2790734d238cf1e319eaee4b44623a3bbb2d37f99b'
INCLUDE = '#include "gameplay/units/native_tu15_e82a0_orientation_tail.hpp"\n'
ORIGINAL_EDGE = ('if(s.services.instruction){s.services.instruction(0xe87f9u);} '
                 '{const auto target=selected(0x11fa50u,s.image);s.push(0xe87f9u,selected(0xe87feu,s.image));'
                 'dispatch(s,target,0xe87f9u,false);}\n')
RAW = re.compile(r'^if\(s\.services\.instruction\)\{s\.services\.instruction\(0xe87feu\);\}'
                 r'[\s\S]*?(?=^throw std::runtime_error)', re.M)
SPAN = re.compile(rf'^{JOIN}:[\s\S]*?(?=^throw std::runtime_error)', re.M)
HOOK = (f'{JOIN}:\n'
        '    if (halo2::native_e82a0_orientation_tail::run(s)) return;\n')


def authenticate(canonical):
    owner = function(canonical, 'run_' + OWNER)
    raw = RAW.search(owner)
    if digest(owner) != ORIGINAL_OWNER or not raw or digest(raw[0]) != ORIGINAL or owner.count(ORIGINAL_EDGE) != 1:
        raise ValueError('Canonical Combat Action E87FE orientation or return edge changed')
    addresses = dict(MAP_CASE.findall(function(canonical, 'selected')))
    if any(addresses.get(key) != key for key in SELECTED.findall(raw[0] + ORIGINAL_EDGE)):
        raise ValueError('Combat Action E87FE TU1.5 operand selection changed')
    return ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', SELECTED.sub(r'\1', raw[0]))


def bound_stage(reference):
    terminal = 's.instruction_literal(0xe88f5u); s.pop();s.gp[4]+=12u;return;\n'
    if digest(reference) != PREPARED or len(CALLBACK.findall(reference)) != 68 or not reference.endswith(terminal):
        raise ValueError('Prepared Combat Action E87FE final RET12 changed')
    return HOOK + reference


def install(canonical, output):
    reference = authenticate(canonical)
    bound = bound_stage(reference)
    owner = function(output, 'run_' + OWNER)
    span = SPAN.search(owner)
    if not span or output.count(owner) != 1 or owner.count(f'\n{JOIN}:') != 1 or owner.count(f'goto {JOIN};') != 1:
        raise ValueError('Prepared Combat Action E87FE lost its result-publication handoff')
    if span[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if span[0] != f'{JOIN}: ' + reference or INCLUDE in output:
        raise ValueError('Prepared Combat Action E87FE orientation changed')
    new_owner = owner[:span.start()] + bound + owner[span.end():]
    return INCLUDE + output.replace(owner, new_owner, 1), [ENTRY]
