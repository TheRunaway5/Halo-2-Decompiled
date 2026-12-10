"""Bind the original cluster-model plane test inside the observed ray."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = '16c908'
OWNER = '16c620'
INGRESS = 'L_native_observed_cluster_model'
NEXT = 'L_native_observed_cluster_model_fraction'
INCLUDE = '#include "physics/runtime/native_tu15_observed_collision_ray_cluster_plane.hpp"\n'
ORIGINAL = '722aea7c27a4219c6093c30afec5f47b79eda997e132a349748af9c828e72748'
PREPARED = 'ae3accee8b0863e9258661510467bba3b6189333f154c63836858f4e2d630cc3'
SPAN = re.compile(r'^if\(s\.services\.instruction\)\{s\.services\.instruction\(0x16c908u\);\}'
                  r'.*?(?=^if\(s\.services\.instruction\)\{s\.services\.instruction\(0x16c9b8u\);\})',
                  re.M | re.S)

NATIVE = f'''{INGRESS}:
    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass() &&
        !halo2::native_tu15_observed_collision_ray_cluster_plane::reference_mode()) {{
        namespace plane = halo2::native_tu15_observed_collision_ray_cluster_plane;
        switch (plane::test(s)) {{
        case plane::Result::skip_model: goto L16ca8f;
        case plane::Result::reject_plane: goto L16ca98;
        case plane::Result::test_fraction: goto {NEXT};
        }}
    }}
'''
CONTINUATION = 's.instruction_literal(0x16c9b8u);'


def bound_stage(reference):
    if digest(reference) != PREPARED or len(CALLBACK.findall(reference)) != 43:
        raise ValueError('Prepared 16C908 cluster-model plane test changed')
    rollback = reference.replace('_mm_mul_ss(', 'halo2::native_tu15_leaves::ordered_mul_ss(')
    rollback = rollback.replace('_mm_add_ss(', 'halo2::native_world_leaves_detail::ordered_add_ss(')
    rollback = rollback.replace('_mm_sub_ss(', 'halo2::native_tu15_leaves::ordered_difference_ss(')
    return NATIVE + rollback


def install(canonical, output):
    raw = function(canonical, f'run_{OWNER}')
    owner = function(output, f'run_{OWNER}')
    original = SPAN.search(raw)
    if not original or digest(original[0]) != ORIGINAL or output.count(owner) != 1:
        raise ValueError('Canonical 16C908 cluster-model plane test changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    bound = bound_stage(reference)
    if owner.count(bound) == 1 and output.count(INCLUDE) == 1:
        if owner.split(bound, 1)[1].startswith((f'{NEXT}: ' + CONTINUATION, f'{NEXT}:\n')):
            return output, [ENTRY]
    source = f'{INGRESS}: ' + reference + CONTINUATION
    if owner.count(source) != 1 or INCLUDE in output:
        raise ValueError('Prepared 16C908 cluster-model plane test or successor changed')
    stage = bound + f'{NEXT}: ' + CONTINUATION
    return INCLUDE + output.replace(owner, owner.replace(source, stage, 1), 1), [ENTRY]
