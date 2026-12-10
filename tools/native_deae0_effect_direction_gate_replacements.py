"""Bind the original DEAE0 direction normalization and its two successors."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df220'
INGRESS = 'L_native_deae0_df220'
JOIN = 'L_native_deae0_df232'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_effect_direction_gate.hpp"\n'
DETAIL = 'halo2::native_deae0_effect_direction_gate'
SPAN = re.compile(r'^if\(s\.services\.instruction\)\{s\.services\.instruction\(0xdf220u\);\}'
                  r'[^\n]*\n[^\n]*\n[^\n]*\n', re.M)
ORIGINAL = '68020c1f28fb19387d2ea07c5025c116d228ef5252f308da8ad388ef03188750'
PREPARED = '0ec90454f4c485843f6873a07a67e3bbb52f9881ad3258edb1f56d7a50929d9e'
SITES = ('df220', 'df225', 'df22c')
NEXT = 's.instruction_literal(0xdf232u); s.xmm[0]=_mm_set_ss(f(r(s.memory,(0x4502c8u),4)));\n'


def bound_stage(reference):
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES or
            reference.count('s.push(0xdf220u,0xdf225u);run_30bd0(s);') != 1):
        raise ValueError('Prepared DF220 direction gate changed')
    return (f'{INGRESS}:\n'
            f'    switch ({DETAIL}::run(s, [&] {{ run_30bd0(s); }})) {{\n'
            '    case 0: break;\n'
            f'    case 0xdf232u: goto {JOIN};\n'
            '    case 0xdf42du: goto Ldf42d;\n'
            '    default: throw std::logic_error("Unexpected DF220 direction gate successor");\n'
            '    }\n' + reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,'))


def install(canonical, output):
    raw = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    original = SPAN.search(raw)
    if not original or digest(original[0]) != ORIGINAL or output.count(owner) != 1:
        raise ValueError('Canonical DF220 direction gate changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    bound = bound_stage(reference)
    if owner.count(bound) == 1 and owner.count(f'\n{JOIN}:') == 1 and output.count(INCLUDE) == 1:
        continuation = owner[owner.index(bound) + len(bound):]
        if continuation.startswith((f'{JOIN}: ' + NEXT, f'{JOIN}:\n')):
            return output, [ENTRY]
    source = f'{INGRESS}: ' + reference + NEXT
    if owner.count(source) != 1 or INCLUDE in output:
        raise ValueError('Prepared DF220 direction gate successor changed')
    return INCLUDE + output.replace(owner, owner.replace(source, bound + f'{JOIN}: ' + NEXT, 1), 1), [ENTRY]
