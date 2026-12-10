"""Bind the two TU1.5 FFA60 ricochet cases to the native response."""

from hashlib import sha256
import re


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_ricochet.hpp"\n'
OWNER = 'halo2::native_projectile_ricochet_tu15'
CALLBACK = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')
STAGES = (
    ('100406', '10050b', 'b32392309580eafaa95f50a84201d3105b304ab6a39e4835c76d43bc4def6cce'),
    ('1006a5', '1006af', '8ce04d8aff97428732794d790055f4126c3fbe51fe2a6e197d15128a26e3a559'),
)


def install(canonical, output):
    reference, replacements = [], []
    for entry, join, digest in STAGES:
        pattern = rf'^L{entry}:[\s\S]*?(?=^L{join}:)'
        matches = re.findall(pattern, canonical, re.M)
        if len(matches) != 1 or sha256(matches[0].encode()).hexdigest() != digest:
            raise ValueError(f'Canonical projectile ricochet branch {entry} changed')
        reference.append(CALLBACK.sub(r's.instruction_literal(\1);', matches[0]))

    if canonical.count('goto L100418;') != 1:
        raise ValueError('Projectile ricochet entry has an unbound caller')

    replacements.append(f'L100406:\n'
                        f'    if (!{OWNER}::matches_response<{OWNER}::Response::bounce_dud>(s)) goto L1006a5;\n'
                        f'    {OWNER}::apply(s, {OWNER}::Response::bounce_dud);\n')
    replacements.append(f'L1006a5:\n'
                        f'    if ({OWNER}::matches_response<{OWNER}::Response::bounce>(s)) {{\n'
                        f'        {OWNER}::apply(s, {OWNER}::Response::bounce);\n'
                        '        goto L10050b;\n    }\n')

    if output.count(INCLUDE) == 1 and all(output.count(body) == 1 for body in replacements):
        return output, ['100418']
    if INCLUDE in output or any(output.count(body) != 1 for body in reference):
        raise ValueError('Prepared projectile ricochet branches changed')
    for old, new in zip(reference, replacements):
        output = output.replace(old, new, 1)
    return INCLUDE + output, ['100418']
