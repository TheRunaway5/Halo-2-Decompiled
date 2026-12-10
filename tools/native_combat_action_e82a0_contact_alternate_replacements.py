"""Bind the alternate E82A0 contact query and object-point fallback."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'Le8652'
JOIN = 'Le86b3'
ENTRIES = ('e8652',)
INCLUDE = '#include "gameplay/units/native_tu15_e82a0_contact_alternate.hpp"\n'
DETAIL = 'halo2::native_e82a0_contact_alternate'
SPAN = re.compile(rf'^{ENTRY}:[\s\S]*?(?=^{JOIN}:)', re.M)
CANONICAL_SHA = '29591de308e6e53344961dbe28ca97b375359ea607a5b59edb63d7afdff1a465'
PREPARED_SHA = 'b994df2fbeaba7044ad18ff30392d69830ca0c645b6f63b86407eb8ff47dbc42'
SITES = ('e8652', 'e8655', 'e8659', 'e865d', 'e8661', 'e8662', 'e8666', 'e8667', 'e866d',
         'e8671', 'e8672', 'e8678', 'e867d', 'e867f', 'e8681', 'e8685', 'e8689', 'e868d',
         'e8691', 'e8693', 'e8697', 'e8699', 'e869e', 'e86a2', 'e86a6', 'e86aa', 'e86ad', 'e86b0')
CALLS = (('e8678', '1864e0', 'e867d'), ('e8699', 'bbe00', 'e869e'))


def prepare(raw):
    if digest(raw) != CANONICAL_SHA:
        raise ValueError('Canonical E8652 alternate contact query changed')
    normalized = re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1',
                        ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw))
    if digest(normalized) != PREPARED_SHA or tuple(CALLBACK.findall(normalized)) != SITES:
        raise ValueError('Prepared E8652 alternate contact query changed')
    return normalized


def binding(reference):
    return (f'{ENTRY}:\n'
            f'    if ({DETAIL}::enabled(s)) {{\n'
            f'        {DETAIL}::run(s, run_1864e0,\n'
            '            [](WorldState& child) { dispatch(child, 0xbbe00u, 0xe8699u, false); });\n'
            f'        goto {JOIN};\n'
            '    }\n'
            + reference.removeprefix(f'{ENTRY}: ').replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,'))


def install(canonical, output):
    raw = function(canonical, 'run_e82a0')
    owner = function(output, 'run_e82a0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or output.count(owner) != 1
            or owner.count(f'\n{ENTRY}:') != 1 or owner.count(f'\n{JOIN}:') != 1):
        raise ValueError('E8652 alternate contact query owner changed')
    reference = prepare(original[0])
    bound = binding(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, list(ENTRIES)
    if current[0] != reference or INCLUDE in output:
        raise ValueError('E8652 alternate contact query or legacy continuation changed')
    return INCLUDE + output.replace(owner, owner[:current.start()] + bound + owner[current.end():], 1), list(ENTRIES)
