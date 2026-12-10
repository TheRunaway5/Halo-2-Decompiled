"""Bind TU1.5 DF07F while preserving its genuine externally routed E82A0 body."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df07f'
INGRESS = 'L_native_deae0_df07f'
JOIN = 'L_native_deae0_df084'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_effect_distance_call.hpp"\n'
DETAIL = 'halo2::native_deae0_effect_distance_call'
SPAN = re.compile(
    rf'^(?:{INGRESS}:|if\(s\.services\.instruction\)\{{s\.services\.instruction\(0xdf07fu\);\}})'
    rf'[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdf084u\);))', re.M,
)
ORIGINAL = 'e785a36b48618b026dbb77ffc5644086efcebbbc569c4ee276c50a61e5525728'
PREPARED = '87b1fe6ca04a49d232c00f51cc08804f3c0e51e04bd2249d2292add7b8fc77b4'
SITES = ('df07f',)
NEXT = 's.instruction_literal(0xdf084u); s.fp.push(ext(f(r(s.memory,(0x2cu+s.gp[4]),4))));\n'


def bound_stage(reference):
    if digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared DF07F original effect distance call changed')
    return (f'{INGRESS}:\n'
            f'    if ({DETAIL}::run(s, [&](auto target, auto site, bool tail) {{\n'
            '        dispatch(s,target,site,tail);\n'
            f'    }})) goto {JOIN};\n'
            + reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,'))


def install(canonical, output):
    raw = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    original, current = SPAN.search(raw), SPAN.search(owner)
    if (not original or not current or digest(original[0]) != ORIGINAL or
            owner.count(f'\n{INGRESS}:') != 1 or output.count(owner) != 1):
        raise ValueError('Canonical DF07F original effect distance call changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'\n{JOIN}:') == 1:
        return output, [ENTRY]
    if (current[0] != f'{INGRESS}: ' + reference or INCLUDE in output or
            not owner[current.end():].startswith(NEXT)):
        raise ValueError('Prepared DF07F effect distance continuation changed')
    rewritten = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, rewritten, 1), [ENTRY]
