"""Bind DF12F origin and attachment scalar selection with both real children."""

import re

from native_deae0_attachment_lookup_replacements import JOIN as ENTRY_LABEL
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df12f'
JOIN = 'Ldf151'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_attachment_scalar.hpp"\n'
DETAIL = 'halo2::native_deae0_attachment_scalar'
SPAN = re.compile(
    rf'^(?:{ENTRY_LABEL}:|(?:if\(s\.services\.instruction\)\{{s\.services\.instruction|s\.instruction_literal)'
    rf'\(0xdf12fu\);)[\s\S]*?(?=^{JOIN}:)',
    re.M,
)
ORIGINAL = 'ab67c856caa1e2cb693bf7773f40a71dcdcf69056796fc4500ee00e8a7a0e10f'
PREPARED = '67be01dd9b2f8fd3f5c003b82682e77d5c859a954749f515cb1087c4c42bc217'
SITES = ('df12f', 'df134', 'df13b', 'df13d', 'df142', 'df144', 'df147', 'df149')
CALLS = (('df12f', 'bbe00', 'df134'), ('df13d', 'e3310', 'df142'))
RESUMES = ('df134', 'df13b', 'df142')


def bound_stage(reference):
    if (tuple(CALLBACK.findall(reference)) != SITES or reference.count('s.push(') != 2 or
            any(reference.count(f's.push(0x{site}u,0x{resume}u);run_{child}(s);') != 1
                for site, child, resume in CALLS) or reference.count(f'goto {JOIN};') != 1):
        raise ValueError('Original DF12F attachment scalar sites or continuations changed')
    body = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    routes = [f'    case 0xdf151u: goto {JOIN};\n']
    for pc in RESUMES:
        label = f'L_deae0_attachment_scalar_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if body.count(marker) != 1:
            raise ValueError(f'Original DF12F attachment scalar resume changed at {pc}')
        body = body.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')
    return (f'{ENTRY_LABEL}:\n'
            f'    switch ({DETAIL}::run(s, [&]() {{ run_bbe00(s); }}, [&]() {{ run_e3310(s); }})) {{\n'
            '    case 0: break;\n' + ''.join(routes) +
            '    default: throw std::logic_error("Unexpected DF12F attachment scalar continuation");\n'
            '    }\n' + body)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if (not phase or not current or digest(phase[0]) != ORIGINAL or output.count(owner) != 1 or
            original.count(f'goto {JOIN};') != 1 or owner.count(f'\n{JOIN}:') != 1):
        raise ValueError('Canonical DF12F attachment scalar or branch changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DF12F attachment scalar changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != f'{ENTRY_LABEL}: '+reference or INCLUDE in output:
        raise ValueError('Prepared DF12F attachment scalar ingress changed')
    body = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
