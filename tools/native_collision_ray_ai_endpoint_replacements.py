"""Bind AI Frame collision-ray cleanup, endpoint, and contact preparation."""

import re

import native_collision_ray_ai_clearance_fraction_replacements as clearance
from native_model_marker_lookup_replacements import digest, function


ENTRY = '16cc53'
INCLUDE = '#include "physics/runtime/native_tu15_ai_frame_collision_ray_endpoint.hpp"\n'
DETAIL = 'halo2::native_tu15_ai_frame_collision_ray_endpoint'
CLEANUP = 'halo2::native_tu15_observed_collision_ray_cluster_cleanup'
CONTACT = 'L_native_ai_frame_collision_ray_contact'
SPAN = re.compile(r'^L16cc53:[\s\S]*?(?=^L16cdb4:)', re.M)
ORIGINAL = '3dca98a44140ba35d03fb775c56a5d817f5315004ac9dd7ec96433a4caf732df'
PREPARED = '71bf8db9ea94cad5a9a6fc132b9b3a4095c17f3820c43bcc0d681e7c0f54e168'
CALLS = (
    ('16ccea', '16bb40', '16ccef', True),
    ('16cd15', '14cdb0', '16cd1a', False),
    ('16cd3e', '14cdb0', '16cd43', False),
    ('16cd8c', '11e600', '16cd91', True),
    ('16cda6', '14cdb0', '16cdab', False),
)


def reference(canonical):
    # The AI clearance admission also authenticates the full parent, TU1.5
    # selected operands, public image, dispatcher, and local leaf body.
    clearance.references(canonical)
    owner = function(canonical, 'run_16c620')
    dispatcher = function(canonical, 'dispatch')
    span = SPAN.search(owner)
    if not span or digest(span[0]) != ORIGINAL or '0x16bb40u' in dispatcher:
        raise ValueError('Canonical AI collision-ray endpoint or required child changed')
    normalized = clearance.SELECTED.sub(r'\1', clearance.clearance.ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', span[0]))
    if digest(normalized) != PREPARED:
        raise ValueError('Prepared AI collision-ray endpoint changed')
    return normalized


def bound_stage(retained):
    if digest(retained) != PREPARED or len(clearance.clearance.CALLBACK.findall(retained)) != 85:
        raise ValueError('Prepared AI collision-ray endpoint changed')
    body = retained
    for site, target, successor, required in CALLS:
        push = f's.push(0x{site}u,0x{successor}u);'
        raw = ('{const auto target=0x' + target + 'u;' + push + f'dispatch(s,target,0x{site}u,false);}}'
               if required else push + f'run_{target}(s);')
        if body.count(raw) != 1:
            raise ValueError(f'Prepared original AI endpoint child changed at {site}')
        body = body.replace(push, f'halo2::native_two_bone_solve::push_word(s,0x{site}u,0x{successor}u);', 1)
    body = body.replace('_mm_mul_ss(', 'halo2::native_tu15_leaves::ordered_mul_ss(')
    body = body.replace('_mm_add_ss(', 'halo2::native_world_leaves_detail::ordered_add_ss(')

    def branch(lines):
        return (f'    if ({DETAIL}::enabled(s)) {{\n' +
                ''.join('        ' + line + '\n' for line in lines) + '    }\n')

    for label, functions in (
        ('L16cc53', (f'{CLEANUP}::clear_plane(s);', 'goto L16cc5f;')),
        ('L16cc58', (f'{CLEANUP}::restore_mask(s);', 'goto L16cc5f;')),
        ('L16cc5f', (f'if ({DETAIL}::publish(s, true)) goto L16ce86;', f'goto {CONTACT};')),
        ('L16cc7e', (f'if ({DETAIL}::publish(s, false)) goto L16ce86;', f'goto {CONTACT};')),
    ):
        marker = label + ': '
        if body.count(marker) != 1:
            raise ValueError(f'Prepared AI endpoint ingress changed at {label}')
        body = body.replace(marker, label + ':\n' + branch(functions), 1)

    marker = 's.instruction_literal(0x16ccd1u);'
    if body.count(marker) != 1:
        raise ValueError('Prepared AI contact ingress changed')
    prepare = branch((f'if ({DETAIL}::prepare(s,',
        '    [](auto &v) { dispatch(v,0x16bb40u,0x16cceau,false); },',
        '    [](auto &v) { run_14cdb0(v); },',
        '    [](auto &v) { dispatch(v,0x11e600u,0x16cd8cu,false); })) goto L16cdb4;',
        'goto L16ce86;'))
    return body.replace(marker, CONTACT + ':\n' + prepare + marker, 1)


def install(canonical, output):
    retained = reference(canonical)
    owner = function(output, 'run_16c620')
    current = SPAN.search(owner)
    dispatcher = function(output, 'dispatch')
    if (not current or output.count(owner) != 1 or '0x16bb40u' in dispatcher or '0x11e600u' in dispatcher or
            dispatcher.count('s.required(site,target,tail);') != 1 or
            any(owner.count('\n' + label + ':') != 1 for label in ('L16cdb4', 'L16ce86'))):
        raise ValueError('Prepared AI collision-ray endpoint exit or dispatcher changed')
    bound = bound_stage(retained)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != retained or INCLUDE in output:
        raise ValueError('Prepared AI collision-ray endpoint ingress changed')
    replacement = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, replacement, 1), [ENTRY]
