"""Bind the AI Frame collision ray's instance and object list requests."""

import re

from native_collision_ray_ai_cluster_model_replacements import AI_GUARD, GUARD, ORIGINAL_OWNER, SELECTED
from native_collision_ray_observed_replacements import INCLUDE, OBSERVED_OBJECTS
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


ENTRY = '16caba'
SPAN = re.compile(r'^L16caba: .*?(?=^L16cb3d: )', re.M | re.S)
ORIGINAL = '0e998d699c4dbc3462b4eb5e79abf1d3a6a1101bf74eb759e7e259ef11a6242d'
PREPARED = 'e04fe7ac8406a146e16618d04461ed933323349733d331c0f86a0aacdcf038e1'
CHILDREN = {
    '24dc90': ('16cad1', '16cad6', '2251d31bcface705452cc652594a7a2ff31f417c4efb3da00c10d895ef8a1a2d'),
    '16e360': ('16cb0b', '16cb10', '8647f5761e17041432b9e1288fe949f006d0b0d40613b2ac929480037367c695'),
    'ba970': ('16cb2d', '16cb32', '8353a5a461d83b45775587c8ebf599dac36feac2dce46df35d71fa72c3b5952e'),
}
NATIVE = OBSERVED_OBJECTS.replace(GUARD, AI_GUARD, 1).replace(
    '::query_cluster_objects(s,', '::query_cluster_objects_from_cluster(s,', 1)
QUERY_MASK = 's.flags.right(s.reg(7,4,0),0x4u,4,false)'


def stage(canonical):
    owner = function(canonical, 'run_16c620')
    selector = function(canonical, 'selected')
    raw = SPAN.search(owner)
    if digest(owner) != ORIGINAL_OWNER or not raw or digest(raw[0]) != ORIGINAL:
        raise ValueError('Canonical AI Frame cluster query changed')
    cases = dict(re.findall(r'case (0x[0-9a-f]+u):return (0x[0-9a-f]+u);', selector))
    if any(cases.get(key) != key for key in SELECTED.findall(raw[0])):
        raise ValueError('AI Frame cluster query TU1.5 operand selection changed')
    reference = SELECTED.sub(r'\1', ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0]))
    if digest(reference) != PREPARED or reference.count(QUERY_MASK) != 1 or any(
            digest(function(canonical, f'run_{child}')) != pin or
            reference.count(f's.push(0x{site}u,0x{resume}u);run_{child}(s);') != 1
            for child, (site, resume, pin) in CHILDREN.items()):
        raise ValueError('Prepared AI Frame cluster query or its local call changed')

    rollback = re.sub(r's\.push\(([^;]+)\);',
                      r'halo2::native_two_bone_solve::push_word(s,\1);', reference.removeprefix('L16caba: '))
    rollback = rollback.replace(
        QUERY_MASK, 'halo2::native_tu15_observed_collision_ray_entry::shift_object_query_mask(s.flags,s.reg(7,4,0))', 1)
    bound = 'L16caba:\n' + NATIVE + rollback
    return reference, bound


def install(canonical, output):
    owner = function(output, 'run_16c620')
    reference, bound = stage(canonical)
    if output.count(owner) != 1 or output.count(INCLUDE) != 1:
        raise ValueError('Prepared AI Frame cluster query owner changed')
    if owner.count(bound) == 1:
        return output, [ENTRY]
    if owner.count(reference) != 1 or owner.count('\nL16cb3d:') != 1:
        raise ValueError('Prepared AI Frame cluster query join changed')
    return output.replace(owner, owner.replace(reference, bound, 1), 1), [ENTRY]
