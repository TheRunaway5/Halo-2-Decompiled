"""Bind the original DEECA effect dispatch through its TU1.5 jump table."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'deeca'
ENTRY_LABEL = 'L_native_deae0_deeca'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_effect_dispatch.hpp"\n'
DETAIL = 'halo2::native_deae0_effect_dispatch'
SPAN = re.compile(
    rf'^(?:{ENTRY_LABEL}:|(?:if\(s\.services\.instruction\)\{{s\.services\.instruction|s\.instruction_literal)'
    r'\(0xdeecau\);)[\s\S]*?(?=^Ldeed5:)', re.M,
)
ORIGINAL = '6590a24ef648cbcedfb4d96784f6165d4e41ba4693edc935545bc397cb7a5a13'
PREPARED = '83dcea734c6ced2c0c250fc5b0976482cebf9522ad5e50dd265f03f9cfa827cf'
TARGETS = ('deed5', 'def41', 'def71', 'def9a', 'df571')
ERROR = 'throw std::runtime_error("Required original solver dispatch target unavailable");'


def bound_stage(reference):
    resume = 's.instruction_literal(0xdeecdu);'
    if len(CALLBACK.findall(reference)) != 3 or reference.count(resume) != 1:
        raise ValueError('Original DEECA effect dispatch changed')
    reference = reference.replace(resume, 'L_deae0_effect_dispatch_resume: '+resume, 1)
    routes = ''.join(f'        case 0x{pc}u: goto L{pc};\n' for pc in TARGETS)
    return (f'{ENTRY_LABEL}:\n'
            f'    if (const auto next = {DETAIL}::run(s, [&](auto raw) {{ return canonical_branch(raw,s.image); }})) {{\n'
            '        if (next->resume_trace) goto L_deae0_effect_dispatch_resume;\n'
            '        switch (next->target) {\n' + routes +
            f'        default: {ERROR}\n'
            '        }\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DEECA effect dispatch changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DEECA effect dispatch changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    unbound = current[0].removeprefix(f'{ENTRY_LABEL}: ').removeprefix(f'{ENTRY_LABEL}:\n')
    if unbound != reference or INCLUDE in output or output.count(owner) != 1:
        raise ValueError('Prepared DEECA effect dispatch ingress changed')
    body = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
