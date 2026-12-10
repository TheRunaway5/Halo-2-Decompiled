"""Bind the native parent handoff and result test around 1864E0."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df05c'
ENTRY_LABEL = 'L_native_deae0_df05c'
JOIN = 'L_native_deae0_df065'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_contact_result.hpp"\n'
DETAIL = 'halo2::native_deae0_contact_result'
SPAN = re.compile(
    rf'^(?:{ENTRY_LABEL}:|(?:if\(s\.services\.instruction\)\{{s\.services\.instruction|s\.instruction_literal)'
    rf'\(0xdf05cu\);)[\s\S]*?(?=^(?:{JOIN}:|[^\n]*instruction(?:_literal)?\(0xdf065u\);))',
    re.M,
)
ORIGINAL = '99f003efcf344782653bce704b319376438505f5fce08246d56a6ba172607529'
PREPARED = 'f33c737aec33f896ffca5d9556a1889f556c40a5279e1024d39d8be22cfa5db8'
CHILD = 'dispatch(s,0x1864e0u,0xdf05cu,false);'


def bound_stage(reference):
    push = 's.push(0xdf05cu,0xdf061u);'
    resume = 's.instruction_literal(0xdf061u);'
    if len(CALLBACK.findall(reference)) != 3 or reference.count(push) != 1 or reference.count(resume) != 1:
        raise ValueError('Original DF05C contact result changed')
    reference = reference.replace(push, 'halo2::native_two_bone_solve::push_word(s,0xdf05cu,0xdf061u);')
    reference = reference.replace(resume, 'L_deae0_contact_result_resume: '+resume)
    return (f'{ENTRY_LABEL}:\n'
            f'    switch ({DETAIL}::run(s, [&]() {{ {CHILD} }})) {{\n'
            '    case 0: break;\n'
            '    case 0xdf061u: goto L_deae0_contact_result_resume;\n'
            f'    case 0xdf065u: goto {JOIN};\n'
            '    case 0xdf0ccu: goto Ldf0cc;\n'
            '    default: throw std::logic_error("Unexpected DF05C contact result continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DF05C contact result changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DF05C contact result changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == owner.count(f'{JOIN}:') == 1:
        return output, [ENTRY]
    unbound = current[0].removeprefix(f'{ENTRY_LABEL}: ').removeprefix(f'{ENTRY_LABEL}:\n')
    marker = 's.instruction_literal(0xdf065u);'
    if (unbound != reference or INCLUDE in output or output.count(owner) != 1 or
            not owner[current.end():].startswith(marker) or owner.count(marker) != 1):
        raise ValueError('Prepared DF05C contact result continuation changed')
    body = owner[:current.start()] + bound + f'{JOIN}: ' + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
