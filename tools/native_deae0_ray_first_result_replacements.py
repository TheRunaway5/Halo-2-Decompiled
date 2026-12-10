"""Bind the original DEAE0 hit/miss result of the first ray query."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df28a'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_ray_first_result.hpp"\n'
DETAIL = 'halo2::native_deae0_ray_first_result'
SPAN = re.compile(r'^(?:(?:if\(s\.services\.instruction\)\{s\.services\.instruction\(0xdf28au\);\})|'
                  rf'(?:s\.instruction_literal\(0xdf28au\);)|(?:    if \({re.escape(DETAIL)}::run\(s\)\)))'
                  r'[\s\S]*?(?=^Ldf304:)', re.M)
ORIGINAL = '5b3c57b272d80c2f62b4592d5126b30ffafb6b964d08ae5f2394bcff7b384065'
PREPARED = '67f7c4952af93f48810c6924ab2b92a6f4ca43210288612ba4365710dffadf92'
SITES = ('df28a', 'df28c', 'df28e', 'df297', 'df29f', 'df2a5', 'df2a9',
         'df2af', 'df2b5', 'df2bb', 'df2bf', 'df2c5', 'df2cb', 'df2d1',
         'df2d5', 'df2db', 'df2e1', 'df2e3', 'df2ea', 'df2f1', 'df2f8',
         'df2fc', 'df300')
CALLER = 's.instruction_literal(0xdf285u); s.push(0xdf285u,0xdf28au);run_16c620(s);\n'
BOUND_CALLER = (CALLER.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,', 1)
                + 'L_deae0_ray_call_return_df28a:\n')
NEXT = 'Ldf304: s.instruction_literal(0xdf304u); s.set(1,(0xb0u+s.gp[4]),4,0);\n'


def bound_stage(reference):
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES or
            reference.count('goto Ldf2e3;') != 1 or reference.count('goto Ldf304;') != 1):
        raise ValueError('Prepared DF28A first ray result changed')
    reference = reference.replace('_mm_mul_ss(', f'{DETAIL}::ordered_mul_ss(')
    reference = reference.replace('_mm_add_ss(', f'{DETAIL}::ordered_add_ss(')
    return f'    if ({DETAIL}::run(s)) goto Ldf304;\n' + reference


def install(canonical, output):
    raw = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if not original or not current or digest(original[0]) != ORIGINAL or output.count(owner) != 1:
        raise ValueError('Canonical DF28A first ray result changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    bound = bound_stage(reference)
    before, after = owner[:current.start()], owner[current.end():]
    if (current[0] == bound and output.count(INCLUDE) == 1 and
            before.endswith((CALLER, BOUND_CALLER))):
        if after.startswith((NEXT, 'Ldf304:\n')):
            return output, [ENTRY]
    if current[0] != reference or INCLUDE in output or not before.endswith(CALLER) or not after.startswith(NEXT):
        raise ValueError('Prepared DF28A first ray result continuation changed')
    return INCLUDE + output.replace(owner, before + bound + after, 1), [ENTRY]
