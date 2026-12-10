"""Bind the AI Frame ray's object-list finish and cluster iteration."""

import re

from native_collision_ray_ai_cluster_model_replacements import AI_GUARD, ORIGINAL_OWNER, SELECTED
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


ENTRIES = ('16cc20', '16cc3c', '16c89f')
DETAIL = 'halo2::native_tu15_observed_collision_ray_entry'
PARTS = (
    ('16cc20', '16cc53', 'b6af16b000b79f14aed85b5ede3a8d28052497c5e5ee204d431015074e02cd69',
     '636e6037dd0553256472a348883fc0fe780194093c5930ddbb59b83a5a5cd8ba'),
    ('16c89f', '16c8a5', 'e3a7924ebfee6d6faa1d099f9ba3cf875907bdd85caac71b36e027d419b5a0ee',
     'dedb36814f546ce532de8d1379ee55ec3e8e143d64c14dc835395f77e191930e'),
)
HANDOFFS = {
    '16cc20': f'if ({DETAIL}::finish_object_list(s)) goto L16cc3c;\n        goto L16cc58;',
    '16cc3c': f'if ({DETAIL}::advance_cluster(s)) goto L16c89f;\n        goto L16cc5f;',
    '16c89f': f'{DETAIL}::reload_cluster_epoch(s);\n        goto L16c8a5;',
}


def stages(canonical):
    owner = function(canonical, 'run_16c620')
    selector = function(canonical, 'selected')
    if digest(owner) != ORIGINAL_OWNER:
        raise ValueError('Canonical AI Frame ray changed')
    cases = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', selector))
    for start, end, original, prepared in PARTS:
        match = re.search(rf'^L{start}: .*?(?=^L{end}: )', owner, re.M | re.S)
        if not match or digest(match[0]) != original:
            raise ValueError(f'Canonical AI Frame cluster iteration at {start} changed')
        if any(cases.get(key) != key for key in SELECTED.findall(match[0])):
            raise ValueError(f'AI Frame cluster iteration TU1.5 operands at {start} changed')
        reference = SELECTED.sub(r'\1', ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', match[0]))
        if digest(reference) != prepared:
            raise ValueError(f'Prepared AI Frame cluster iteration at {start} changed')
        bound = reference
        for entry, handoff in HANDOFFS.items():
            label = f'L{entry}: '
            if label in bound:
                hook = (f'{label}\n'
                        f'    {AI_GUARD}\n'
                        '        !halo2::native_collision_ray_detail::bypass()) {\n'
                        f'        {handoff}\n'
                        '    }\n')
                bound = bound.replace(label, hook, 1)
        yield reference, bound


def install(canonical, output):
    owner = function(output, 'run_16c620')
    if output.count(owner) != 1:
        raise ValueError('Prepared AI Frame 16C620 owner is ambiguous')
    updated = owner
    for reference, bound in stages(canonical):
        if updated.count(bound) == 1:
            continue
        if updated.count(reference) != 1:
            raise ValueError('Prepared AI Frame cluster iteration or its successor changed')
        updated = updated.replace(reference, bound, 1)
    return output.replace(owner, updated, 1), list(ENTRIES)
