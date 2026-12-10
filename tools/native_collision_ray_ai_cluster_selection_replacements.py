"""Bind cluster query setup and BSP leaf selection in the AI Frame ray."""

import re

from native_collision_ray_ai_cluster_model_replacements import AI_GUARD, GUARD, ORIGINAL_OWNER, SELECTED
from native_collision_ray_cluster_plane_replacements import INGRESS as MODEL_INGRESS
from native_collision_ray_observed_replacements import (
    INCLUDE, OBSERVED_CLUSTER, OBSERVED_CLUSTERS, OBSERVED_HIT_CLUSTERS,
)
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


ENTRIES = ('16c7c1', '16c7c4', '16c8a5')
PARTS = (
    ('16c7c1', r'L16c89f: ', '74ee44daec739c3603205f897b5c483b3608477711e80360f5e5fb917e32806a',
     'ee85b127de9768adcfc9204d2729f05ea92c04b74912da6702772f07d2cf33ba'),
    ('16c8a5', r'if\(s\.services\.instruction\)\{s\.services\.instruction\(0x16c908u\);\}',
     'd1a7122f616850a00dfb273e1bbde86a24b876d530f67349f9addb62c9f2aafc',
     'fdbaf6e8d59cd8bdcc035d22f58245bcf285a90ae13f0efa4c1fd1383ce8f395'),
)
HOOKS = {
    '16c7c1': OBSERVED_CLUSTERS,
    '16c7c4': OBSERVED_HIT_CLUSTERS,
    '16c8a5': OBSERVED_CLUSTER,
}
INSTANCE_INCREMENT = ('w(s.memory,s.observe,0x16c852u,(0x4f44ecu),4,'
                      's.flags.increment(r(s.memory,(0x4f44ecu),4),4,false));')


def stages(canonical):
    owner = function(canonical, 'run_16c620')
    selector = function(canonical, 'selected')
    if digest(owner) != ORIGINAL_OWNER:
        raise ValueError('Canonical AI Frame ray changed')
    cases = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', selector))
    for start, end, original, prepared in PARTS:
        match = re.search(rf'^L{start}: .*?(?=^{end})', owner, re.M | re.S)
        if not match or digest(match[0]) != original:
            raise ValueError(f'Canonical AI Frame cluster selection at {start} changed')
        if any(cases.get(key) != key for key in SELECTED.findall(match[0])):
            raise ValueError(f'AI Frame cluster selection TU1.5 operands at {start} changed')
        reference = SELECTED.sub(r'\1', ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', match[0]))
        if digest(reference) != prepared:
            raise ValueError(f'Prepared AI Frame cluster selection at {start} changed')
        replacement = reference
        if start == '16c7c1':
            if reference.count(INSTANCE_INCREMENT) != 1:
                raise ValueError('Prepared AI Frame instance epoch increment changed')
            replacement = replacement.replace(
                INSTANCE_INCREMENT, 'halo2::native_tu15_observed_collision_ray_entry::increment_instance_epoch(s);', 1)
        for entry, hook in HOOKS.items():
            label = f'L{entry}: '
            if label in replacement:
                replacement = replacement.replace(label, label.rstrip()+'\n'+hook.replace(GUARD, AI_GUARD, 1), 1)
        yield reference, replacement


def install(canonical, output):
    owner = function(output, 'run_16c620')
    if (output.count(owner) != 1 or owner.count(f'\n{MODEL_INGRESS}:') != 1
            or output.count(INCLUDE) != 1):
        raise ValueError('Prepared AI Frame cluster selection continuations changed')
    updated = owner
    for reference, replacement in stages(canonical):
        if updated.count(replacement) == 1:
            continue
        if updated.count(reference) != 1:
            raise ValueError('Prepared AI Frame cluster selection or its successor changed')
        updated = updated.replace(reference, replacement, 1)
    return output.replace(owner, updated, 1), list(ENTRIES)
