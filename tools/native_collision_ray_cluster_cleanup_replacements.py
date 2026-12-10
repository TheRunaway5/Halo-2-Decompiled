"""Bind the two cluster cleanup ingresses immediately before the shared ray endpoint."""

import re

from native_collision_ray_observed_replacements import CANONICAL, OBSERVED_ENDPOINT, RAY
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = '16cc53'
INCLUDE = '#include "physics/runtime/native_tu15_observed_collision_ray_cluster_cleanup.hpp"\n'
DETAIL = 'halo2::native_tu15_observed_collision_ray_cluster_cleanup'
SPAN = re.compile(r'^L16cc53:[\s\S]*?(?=^L16cc5f:)', re.M)
ORIGINAL = '19aeeec69109eeb04580f8f9134924a3ac3203e95baeb1400b4a841489d48880'
PREPARED = 'ca7f36f8920bd778d674fc9e8fb73fd82842eac71964d45a4fbf44f1d1ddf526'
SITES = ('16cc53', '16cc56', '16cc58')


def bound_stage(reference):
    if digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES:
        raise ValueError('Prepared 16CC53 and 16CC58 collision ray cleanup changed')
    return reference.replace('L16cc53: ', 'L16cc53:\n'
        f'    if ({DETAIL}::enabled(s.image)) {{\n'
        f'        {DETAIL}::clear_plane(s);\n'
        '        goto L16cc5f;\n'
        '    }\n', 1).replace('L16cc58: ', 'L16cc58:\n'
        f'    if ({DETAIL}::enabled(s.image)) {{\n'
        f'        {DETAIL}::restore_mask(s);\n'
        '        goto L16cc5f;\n'
        '    }\n', 1)


def install(canonical, output):
    original, owner = (function(source, 'run_' + RAY) for source in (canonical, output))
    source, current = SPAN.search(original), SPAN.search(owner)
    if (digest(original) != CANONICAL[RAY] or not source or digest(source[0]) != ORIGINAL or not current or
            output.count(owner) != 1 or not owner[current.end():].startswith('L16cc5f:\n' + OBSERVED_ENDPOINT) or
            any(owner.count('\n' + label + ':') != 1 for label in ('L16cc53','L16cc58','L16cc5f'))):
        raise ValueError('Canonical Live Support collision ray cleanup or endpoint ingress changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', source[0])
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output:
        raise ValueError('Prepared Live Support cluster cleanup ingress changed')
    replacement = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, replacement, 1), [ENTRY]
