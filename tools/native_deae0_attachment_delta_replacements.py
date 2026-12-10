"""Bind the ordered DEAE0 attachment delta between two original calls."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df1e6'
ENTRY_LABEL = 'L_native_deae0_df1e6'
JOIN = 'L_native_deae0_df220'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_attachment_delta.hpp"\n'
DETAIL = 'halo2::native_deae0_attachment_delta'
ORIGINAL = '1666f0190024290e2607a2b870df98d3fbf5099f9fe1f87e0422c6559f5dacbd'
PREPARED = '63016ddec2693f832f0a395f309addbc7191b10012ddba323f5a4a24ee3e44d4'
SITES = ('df1e6', 'df1ec', 'df1f2', 'df1f8', 'df1fe', 'df204', 'df20a', 'df210', 'df216', 'df21a')
CALL_IN = 's.push(0xdf1e1u,0xdf1e6u);run_e18d0(s);'
BOUND_CALL_IN = 'halo2::native_two_bone_solve::push_word(s,0xdf1e1u,0xdf1e6u);run_e18d0(s);'
CALL_OUT = 's.push(0xdf220u,0xdf225u);run_30bd0(s);'
SITE = r'(?:if\(s\.services\.instruction\)\{s\.services\.instruction|s\.instruction_literal)'
SPAN = re.compile(rf'^(?:{ENTRY_LABEL}:|{SITE}\(0xdf1e6u\);)[\s\S]*?(?=^(?:{JOIN}:|{SITE}\(0xdf220u\);))', re.M)


def bound_stage(reference):
    if digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared DF1E6 attachment delta or sites changed')
    return f'{ENTRY_LABEL}:\n    if ({DETAIL}::run(s)) goto {JOIN};\n' + reference


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if (not phase or not current or digest(phase[0]) != ORIGINAL or output.count(owner) != 1 or
            not original[:phase.start()].endswith(CALL_IN + '\n') or
            not original[phase.end():].startswith(
                'if(s.services.instruction){s.services.instruction(0xdf220u);} ' + CALL_OUT)):
        raise ValueError('Canonical DF1E6 attachment delta or original caller changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    bound = bound_stage(reference)
    before, after = owner[:current.start()], owner[current.end():]
    joined = f'{JOIN}: '
    continuation = 's.instruction_literal(0xdf220u); ' + CALL_OUT
    if (current[0] == bound and before.endswith((CALL_IN + '\n', BOUND_CALL_IN + '\n')) and
            owner.count(f'\n{JOIN}:') == 1 and
            (after.startswith(joined + continuation) or after.startswith(f'{JOIN}:\n')) and
            output.count(INCLUDE) == 1):
        return output, [ENTRY]
    if not before.endswith(CALL_IN + '\n') or not after.removeprefix(joined).startswith(continuation):
        raise ValueError('Prepared DF1E6 attachment delta original call routes changed')
    if current[0].removeprefix(ENTRY_LABEL + ': ') != reference or INCLUDE in output:
        raise ValueError('Prepared DF1E6 attachment delta ingress changed')
    body = before + bound + joined + after.removeprefix(joined)
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
