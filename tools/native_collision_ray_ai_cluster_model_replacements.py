"""Use the authenticated cluster-model kernels in the AI Frame ray copy."""

import re

import native_collision_ray_cluster_hit_replacements as hit
import native_collision_ray_cluster_plane_replacements as plane
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


OWNER = '16c620'
ORIGINAL_OWNER = '0bc8ff514c3b0f762772e606886ea6353cddbf89c538f1dc398ce3f7141aab1c'
ORIGINAL_PLANE = '4a0c930d76abd83884fcfd24ba81d7ae90aa0fd708dfb28cb804094ac8705886'
ORIGINAL_HIT = '68b26b0886a7084706244c75461e4e149e924f3a965d45be08696d33437f512d'
PREPARED_HIT = '58df885e09a8969b4bf741d18881c0e5d21e023f22e0a401e924f4db1b23b3df'
ENTRIES = (plane.ENTRY, hit.ENTRY)
SELECTED = re.compile(r'selected\((0x[0-9a-f]+u),s\.image\)')
GUARD = 'if (!halo2::native_collision_ray_detail::reference_mode() &&'
AI_GUARD = ('if (s.image == halo2::SourcePhysicsContactImage::TitleUpdate15 && !s.active_mmx &&\n'
            '        !halo2::native_collision_ray_detail::reference_mode() &&')


def prepare(canonical):
    original = function(canonical, f'run_{OWNER}')
    selector = function(canonical, 'selected')
    plane_span = plane.SPAN.search(original)
    hit_span = hit.SPAN.search(original)
    if (digest(original) != ORIGINAL_OWNER or not plane_span or not hit_span or
            digest(plane_span[0]) != ORIGINAL_PLANE or digest(hit_span[0]) != ORIGINAL_HIT):
        raise ValueError('Canonical AI Frame cluster-model owners changed')

    cases = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', selector))
    if any(cases.get(key) != key for key in SELECTED.findall(plane_span[0] + hit_span[0])):
        raise ValueError('AI Frame cluster-model TU1.5 operand selection changed')
    references = tuple(SELECTED.sub(r'\1', ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', span[0]))
                       for span in (plane_span, hit_span))
    if digest(references[0]) != plane.PREPARED or digest(references[1]) != PREPARED_HIT:
        raise ValueError('Prepared AI Frame cluster-model owners changed')
    return references


def bound_stages(reference_plane, reference_hit):
    # The AI copy clears the C1 bit explicitly and uses its older spill adapter.
    # The shared qualified spill commits that bit and the pop with the store.
    live_hit = reference_hit.replace('s.fp.status&=~0x200u;', '')
    live_hit = live_hit.replace('native_single_spill(', 'halo2::native_bsp_segment_detail::spill_reference(')
    if digest(live_hit) != hit.PREPARED:
        raise ValueError('AI Frame cluster-model x87 compatibility changed')
    bound_plane = plane.bound_stage(reference_plane).replace(GUARD, AI_GUARD, 1)
    bound_hit = hit.bound_stage(live_hit).replace(GUARD, AI_GUARD, 1)
    return bound_plane + bound_hit


def install(canonical, output):
    reference_plane, reference_hit = prepare(canonical)
    owner = function(output, f'run_{OWNER}')
    bindings = bound_stages(reference_plane, reference_hit)
    source = reference_plane + reference_hit + 'L16ca8f: '
    bound = bindings + 'L16ca8f: '
    includes = plane.INCLUDE + hit.INCLUDE
    if output.count(owner) != 1:
        raise ValueError('Prepared AI Frame 16C620 owner is ambiguous')
    if owner.count(bound) == 1 and output.count(plane.INCLUDE) == output.count(hit.INCLUDE) == 1:
        return output, list(ENTRIES)
    if owner.count(source) != 1 or plane.INCLUDE in output or hit.INCLUDE in output:
        raise ValueError('Prepared AI Frame cluster-model owner or its continuation changed')
    return includes + output.replace(owner, owner.replace(source, bound, 1), 1), list(ENTRIES)
