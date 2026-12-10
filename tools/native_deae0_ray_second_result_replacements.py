"""Bind the original DEAE0 hit/miss result of the second ray query."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df324'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_ray_second_result.hpp"\n'
DETAIL = 'halo2::native_deae0_ray_second_result'
SPAN = re.compile(r'^(?:(?:if\(s\.services\.instruction\)\{s\.services\.instruction\(0xdf324u\);\})|'
                  rf'(?:s\.instruction_literal\(0xdf324u\);)|(?:    if \({re.escape(DETAIL)}::run\(s\)\)))'
                  r'[\s\S]*?(?=^Ldf42d:)', re.M)
ORIGINAL = 'f50d6fb9d664163fa6157518fb2d51bada0270e017dabc799cbd9cebc7722de1'
PREPARED = 'c5a16d5cd2f5ed81b4cf5a64bda2fb24b034fc93ad4a6c4413e421d25dfce68e'
SITES = ('df324', 'df326', 'df32c', 'df332', 'df33b', 'df341', 'df347', 'df34d',
         'df356', 'df35f', 'df365', 'df369', 'df36d', 'df373', 'df377', 'df37b',
         'df381', 'df385', 'df389', 'df38f', 'df393', 'df397', 'df39b', 'df3a1',
         'df3a5', 'df3a9', 'df3ad', 'df3b5', 'df3b9', 'df3bd', 'df3c1', 'df3c5',
         'df3c9', 'df3cc', 'df3ce', 'df3d7', 'df3db', 'df3df', 'df3e5', 'df3ee',
         'df3f2', 'df3f6', 'df3fc', 'df405', 'df409', 'df40d', 'df413', 'df415',
         'df419', 'df41d', 'df421', 'df425', 'df429')
CALLER = 's.instruction_literal(0xdf31fu); s.push(0xdf31fu,0xdf324u);run_16c620(s);\n'
BOUND_CALLER = (CALLER.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,', 1)
                + 'L_deae0_ray_call_return_df324:\n')
NEXT = 'Ldf42d: s.instruction_literal(0xdf42du); s.set(0,r(s.memory,(0x390u+s.gp[3]),4),4,0);\n'


def bound_stage(reference):
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES or
            reference.count('goto Ldf415;') != 2 or reference.count('goto Ldf42d;') != 1):
        raise ValueError('Prepared DF324 second ray result changed')
    reference = reference.replace('_mm_mul_ss(', f'{DETAIL}::ordered_mul_ss(')
    reference = reference.replace('_mm_add_ss(', f'{DETAIL}::ordered_add_ss(')
    reference = reference.replace('_mm_sub_ss(', f'{DETAIL}::ordered_difference_ss(')
    return f'    if ({DETAIL}::run(s)) goto Ldf42d;\n' + reference


def install(canonical, output):
    raw = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if not original or not current or digest(original[0]) != ORIGINAL or output.count(owner) != 1:
        raise ValueError('Canonical DF324 second ray result changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    bound = bound_stage(reference)
    before, after = owner[:current.start()], owner[current.end():]
    if (current[0] == bound and output.count(INCLUDE) == 1 and
            before.endswith((CALLER, BOUND_CALLER))):
        if after.startswith((NEXT, 'Ldf42d:\n')):
            return output, [ENTRY]
    if current[0] != reference or INCLUDE in output or not before.endswith(CALLER) or not after.startswith((NEXT, 'Ldf42d:\n')):
        raise ValueError('Prepared DF324 second ray result continuation changed')
    return INCLUDE + output.replace(owner, before + bound + after, 1), [ENTRY]
