"""Bind E82A0's effect delta between the transform and normalization calls."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'e83b0'
INCLUDE = '#include "gameplay/units/native_tu15_e82a0_effect_delta.hpp"\n'
ORIGINAL = '4aa00b6159ded2366733f35d2690191bf26c0bcff09345016250ba8bdf3f93d1'
PREPARED = '4c3de52bf9d1a2e972728f63a6ab67ea4d05fb83a9aa2892d169c9ad22d510fd'
SPAN = re.compile(r'^if\(s\.services\.instruction\)\{s\.services\.instruction\(0xe83b0u\);\}'
                  r'.*?(?=^if\(s\.services\.instruction\)\{s\.services\.instruction\(0xe83eau\);\})',
                  re.M | re.S)
INGRESS = 'L_native_e82a0_effect_normalization'
BEFORE = ('s.instruction_literal(0xe83abu); {const auto target=0xe18d0u;'
          's.push(0xe83abu,0xe83b0u);dispatch(s,target,0xe83abu,false);}\n')
AFTER = ('s.instruction_literal(0xe83eau); {const auto target=0x30bd0u;'
         's.push(0xe83eau,0xe83efu);dispatch(s,target,0xe83eau,false);}\n')
NATIVE_HANDOFF = (f'{INGRESS}:\n'
                  '    switch (halo2::native_e82a0_ray_setup::gate(s, [&] {\n'
                  '        dispatch(s,0x30bd0u,0xe83eau,false);\n'
                  '    })) {\n')


def prepare(original):
    lowered = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original)
    return re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1', lowered)


def bound_stage(reference):
    if digest(reference) != PREPARED or len(CALLBACK.findall(reference)) != 10:
        raise ValueError('Prepared E83B0 effect delta changed')
    rollback = reference.replace('_mm_sub_ss(', 'halo2::native_tu15_leaves::ordered_difference_ss(')
    return ('    if (halo2::native_e82a0_effect_delta::run(s)) goto '+INGRESS+';\n'
            + rollback)


def install(canonical, output):
    raw = function(canonical, 'run_e82a0')
    owner = function(output, 'run_e82a0')
    original = SPAN.search(raw)
    if not original or digest(original[0]) != ORIGINAL or output.count(owner) != 1:
        raise ValueError('Canonical E83B0 effect delta changed')
    reference = prepare(original[0])
    bound = bound_stage(reference)
    stage = bound+f'{INGRESS}: '+AFTER
    if owner.count(stage) == 1 and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if (owner.count(bound+NATIVE_HANDOFF) == 1 and output.count(INCLUDE) == 1 and
            output.count('#include "gameplay/units/native_tu15_e82a0_ray_setup.hpp"\n') == 1):
        return output, [ENTRY]
    source = BEFORE+reference+AFTER
    if owner.count(source) != 1 or INCLUDE in output:
        raise ValueError('Prepared E83B0 effect delta or its call boundaries changed')
    return INCLUDE + output.replace(owner, owner.replace(source, BEFORE+stage, 1), 1), [ENTRY]
