"""Bind the TU1.5 material impact response effect request."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_impact_effect.hpp"\n'
DETAIL = 'halo2::native_projectile_impact_effect'
ROUTES = ('100118', '100129', '100130', '100137', '10013e', '100145')
JOIN = '10014a'
END = '10018d'
RAW_PIN = '20867760f5ad7d47954c47f391703e219c4dcfb259442c426b7400f47c5edbd6'
PREPARED_PIN = '1d1ec9694c8e2f5490ac0691d177b103a9f175de3fc11ec72d9ddda3c8956b54'
SPAN = re.compile(r'^L100118:[\s\S]*?(?=^[^\n]*instruction(?:_literal)?\(0x10018du\);)', re.M)
BOUND = ''.join(f'L{pc}:\n    {DETAIL}::select<{kind}>(s);\n' +
                ('    goto L10014a;\n' if kind < 5 else '')
                for kind, pc in enumerate(ROUTES)) + f'L{JOIN}:\n    {DETAIL}::prepare_presentation(s);\n'


def install(canonical, prepared):
    original_owner = function(canonical, 'run_ffa60')
    owner = function(prepared, 'run_ffa60')
    original = SPAN.search(original_owner)
    current = SPAN.search(owner)
    if not original or not current or digest(original[0]) != RAW_PIN:
        raise ValueError('Original projectile impact effect request changed')
    labels = re.findall(r'^L([0-9a-f]+):', original[0], re.M)
    outside = original_owner[:original.start()] + original_owner[original.end():]
    incoming = set(labels).intersection(re.findall(r'goto L([0-9a-f]+);', outside))
    literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    if labels != [*ROUTES, JOIN] or incoming != set(ROUTES) or digest(literal) != PREPARED_PIN:
        raise ValueError('Original projectile impact effect routing changed')
    if current[0] == BOUND and prepared.count(INCLUDE) == 1:
        return prepared, labels
    if current[0] != literal or INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Unexpected prepared projectile impact effect request')
    replaced = owner[:current.start()] + BOUND + owner[current.end():]
    return INCLUDE + prepared.replace(owner, replaced, 1), labels
