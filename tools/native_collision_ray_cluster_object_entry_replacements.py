"""Route all cluster-model outcomes into the existing native object query."""

import re

from native_collision_ray_observed_replacements import OBSERVED_OBJECTS
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


ENTRY = '16ca98'
OWNER = '16c620'
ORIGINAL = '3fff9340a413dd50bc11b8d9617e1e12a45da78da4d66f0ce33a454738079440'
PREPARED = 'b03ab7307fa844cd41cc857554a5495ada02cb1ff4660e28926b7d7520fca72f'
SPAN = re.compile(r'^L16ca98: .*?(?=^L16caba: )', re.M | re.S)
INGRESSES = {
    '16ca98': 'rejected_model',
    '16caa7': 'published_model',
    '16cab3': 'no_structure',
}
LAST_CHILD = '[](auto &v) { run_ba970(v); }))'


def bound_stage(reference):
    if digest(reference) != PREPARED or OBSERVED_OBJECTS.count(LAST_CHILD) != 1:
        raise ValueError('Prepared cluster-object continuation changed')
    for pc, ingress in INGRESSES.items():
        label = f'L{pc}: '
        if reference.count(label) != 1:
            raise ValueError(f'Prepared cluster-object entry {pc} changed')
        entry = f'halo2::native_tu15_observed_collision_ray_entry::ClusterObjectEntry::{ingress}'
        call = OBSERVED_OBJECTS.replace(LAST_CHILD, f'[](auto &v) {{ run_ba970(v); }}, {entry}))')
        reference = reference.replace(label, label.rstrip()+'\n'+call, 1)
    return reference


def install(canonical, output):
    raw = function(canonical, f'run_{OWNER}')
    owner = function(output, f'run_{OWNER}')
    original = SPAN.search(raw)
    if not original or digest(original[0]) != ORIGINAL or output.count(owner) != 1:
        raise ValueError('Canonical cluster-object continuation changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    bound = bound_stage(reference)
    if owner.count(bound) == 1:
        return output, [ENTRY]
    if owner.count(reference) != 1 or OBSERVED_OBJECTS not in owner:
        raise ValueError('Prepared cluster-object entry or existing native dispatch changed')
    return output.replace(owner, owner.replace(reference, bound, 1), 1), [ENTRY]
