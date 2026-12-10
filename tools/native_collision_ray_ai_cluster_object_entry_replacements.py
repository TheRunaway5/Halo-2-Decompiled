"""Use the native cluster-object entry checks in the AI Frame ray copy."""

import re

from native_collision_ray_ai_cluster_model_replacements import AI_GUARD, ORIGINAL_OWNER, SELECTED
from native_collision_ray_cluster_object_entry_replacements import INGRESSES
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


ENTRY = '16ca8f'
INCLUDE = '#include "physics/runtime/native_tu15_observed_collision_ray_entry.hpp"\n'
SPAN = re.compile(r'^L16ca8f: .*?(?=^L16caba: )', re.M | re.S)
ORIGINAL = '83bd599712ebb4c1fa6e244155adf5c2196ea0cad422ffcded357a1548b4df38'
PREPARED = '0551ce3af5d5372636974c8dadbe14a387a818d96a10305718afcb4c16e87a65'
ROUTES = {ENTRY: 'no_model', **INGRESSES}
DETAIL = 'halo2::native_tu15_observed_collision_ray_entry'


def stage(canonical):
    owner = function(canonical, 'run_16c620')
    selector = function(canonical, 'selected')
    raw = SPAN.search(owner)
    if digest(owner) != ORIGINAL_OWNER or not raw or digest(raw[0]) != ORIGINAL:
        raise ValueError('Canonical AI Frame cluster-object entry changed')
    cases = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', selector))
    if any(cases.get(key) != key for key in SELECTED.findall(raw[0])):
        raise ValueError('AI Frame cluster-object TU1.5 operand selection changed')
    reference = SELECTED.sub(r'\1', ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0]))
    if digest(reference) != PREPARED:
        raise ValueError('Prepared AI Frame cluster-object entry changed')

    bound = reference
    for address, entry in ROUTES.items():
        label = f'L{address}: '
        hook = (f'{label}\n'
                f'    {AI_GUARD}\n'
                '        !halo2::native_collision_ray_detail::bypass()) {\n'
                f'        if ({DETAIL}::enter_cluster_objects(s, {DETAIL}::ClusterObjectEntry::{entry})) goto L16caba;\n'
                '        goto L16cc5f;\n'
                '    }\n')
        if bound.count(label) != 1:
            raise ValueError(f'Prepared AI Frame cluster-object entry {address} changed')
        bound = bound.replace(label, hook, 1)
    return reference, bound


def install(canonical, output):
    reference, bound = stage(canonical)
    owner = function(output, 'run_16c620')
    if output.count(owner) != 1:
        raise ValueError('Prepared AI Frame 16C620 owner is ambiguous')
    if owner.count(bound) == 1 and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if owner.count(reference) != 1 or INCLUDE in output:
        raise ValueError('Prepared AI Frame cluster-object site or successor changed')
    return INCLUDE + output.replace(owner, owner.replace(reference, bound, 1), 1), [ENTRY]
