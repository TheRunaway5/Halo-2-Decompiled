"""Bind the native fraction check and publication for a cluster-model ray hit."""

import re

from native_collision_ray_cluster_plane_replacements import NEXT as INGRESS, OWNER
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = '16c9b8'
INCLUDE = '#include "physics/runtime/native_tu15_observed_collision_ray_cluster_hit.hpp"\n'
ORIGINAL = 'b21c3c469e4ffd0ab83005dcf3c883d5ecee492ec8c4fd7d76c250f3f8457a22'
PREPARED = '2cd1520e68dda44180ac77ee7407928101f03c9353766b41b78a21087ce9a0e7'
SPAN = re.compile(r'^if\(s\.services\.instruction\)\{s\.services\.instruction\(0x16c9b8u\);\}'
                  r'.*?(?=^L16ca8f: )', re.M | re.S)
NEXT = 'L16ca8f:\n'
NATIVE = f'''{INGRESS}:
    if (!halo2::native_collision_ray_detail::reference_mode() &&
        !halo2::native_collision_ray_detail::bypass() &&
        !halo2::native_tu15_observed_collision_ray_cluster_hit::reference_mode()) {{
        if (halo2::native_tu15_observed_collision_ray_cluster_hit::publish(s)) goto L16caa7;
        goto L16ca98;
    }}
'''
SPILL = ('w(s.memory,s.observe,0x16c9beu,(0x18u+s.gp[4]),4,'
         'halo2::native_bsp_segment_detail::spill_reference(s.fp.st(0),s.fp.status));s.fp.pop();')
LOAD = re.compile(r's\.fp\.push\(ext\(f\((r\(s\.memory,\(0x(?:18|30|34)u\+s\.gp\[4\]\),4\))\)\)\);')


def bound_stage(reference):
    if digest(reference) != PREPARED or len(CALLBACK.findall(reference)) != 59 or reference.count(SPILL) != 1:
        raise ValueError('Prepared 16C9B8 cluster-model fraction check changed')
    rollback, loads = LOAD.subn(r's.fp.push(halo2::native_two_bone_solve::x87::load(\1));', reference)
    if loads != 3:
        raise ValueError('Prepared 16C9B8 cluster-model fraction loads changed')
    rollback = rollback.replace(SPILL, 'halo2::native_two_bone_solve::x87::store_pop(s,0x16c9beu,0x18u+s.gp[4]);')
    rollback = rollback.replace('_mm_sub_ss(', 'halo2::native_tu15_leaves::ordered_difference_ss(')
    return NATIVE + rollback


def install(canonical, output):
    raw = function(canonical, f'run_{OWNER}')
    owner = function(output, f'run_{OWNER}')
    original = SPAN.search(raw)
    if not original or digest(original[0]) != ORIGINAL or output.count(owner) != 1:
        raise ValueError('Canonical 16C9B8 cluster-model fraction check changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    bound = bound_stage(reference)
    if owner.count(bound + NEXT) == 1 and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    source = f'{INGRESS}: ' + reference + NEXT
    if owner.count(source) != 1 or INCLUDE in output:
        raise ValueError('Prepared 16C9B8 cluster-model fraction check or successor changed')
    return INCLUDE + output.replace(owner, owner.replace(source, bound + NEXT, 1), 1), [ENTRY]
