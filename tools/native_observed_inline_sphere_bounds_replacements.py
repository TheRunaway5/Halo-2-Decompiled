"""Bind the complete observed sphere and box bounds entries in LiveSupport."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body
from native_model_marker_lookup_replacements import function


ENTRY = '306de0'
OWNER = 'source_run_physics_live_support_tu15'
INCLUDE = '#include "physics/runtime/native_observed_inline_sphere_bounds.hpp"\n'
CANONICAL = '6345d699edfafbcc36643f9be25aa7a88e572d942fc8828950c4db658d40e7af'


def install(canonical, prepared, *, literal):
    from specialize_native_operands import group_literal_stack_pops

    original = owner_body(canonical, ENTRY, 'WorldState')
    current = owner_body(prepared, ENTRY, 'WorldState')
    if digest(original) != CANONICAL or len(CALLBACK.findall(original)) != 76:
        raise ValueError('Canonical inline sphere bounds changed')
    expected = original
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        expected, _ = group_literal_stack_pops(expected)
    if current != expected or INCLUDE in prepared:
        raise ValueError(f'Prepared inline sphere bounds changed: {digest(current)}')
    for source in (canonical, prepared):
        public = function(source, OWNER)
        private = function(source, 'dispatch')
        if ('constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public or
                public.count(f'case 0x{ENTRY}u:run_{ENTRY}(s);break;') != 1 or
                private.count(f'case 0x{ENTRY}u:run_{ENTRY}(s);return;') != 1 or
                source.count(f'run_{ENTRY}(s);') != 2):
            raise ValueError('LiveSupport inline sphere bounds route changed')

    tag = 'true' if literal else 'false'
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_observed_inline_sphere_bounds::run<{tag}>(s);\n}}')
    prepared = INCLUDE + prepared.replace(current, wrapper, 1)
    prepared, box = bind_box(canonical, prepared, '306690', literal=literal)
    prepared, convex = bind_box(canonical, prepared, '306760', literal=literal)
    return prepared, {
        ENTRY: dict(owner=OWNER, original_body_sha256=CANONICAL, observation_sites=76,
                    literal_callbacks=literal, reference_body_retained=False),
        **box,
        **convex,
    }


def bind_box(canonical, prepared, entry, *, literal):
    from specialize_native_operands import group_literal_stack_pops

    routes = [f'case 0x{entry}u:run_{entry}(s);{action};' for action in ('break', 'return')]
    tag = str(literal).lower()
    if entry == '306690':
        pin = 'b2d5376d897364d112af6901d04a9ee252ab00164a788bc1dee612f12706509c'
        sites = 48
        routes.append('s.push(0x306779u,0x30677eu);run_306690(s);')
        invoke = f'box<{tag}>(s)'
        handoff = {'caller_sites': {'306779':'30677e'}}
    else:
        pin = '0308a834616f0cbfd5fd47729cbf97f856976a169b764ae68b5e53120dd7b7c5'
        sites = 13
        invoke = f'convex_box<{tag}>(s, [](auto &active) {{ run_306690(active); }})'
        handoff = {'child_sites': {'306779':'306690'}}
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    if (digest(original) != pin or len(CALLBACK.findall(original)) != sites or
            any(source.count(f'run_{entry}(s);') != len(routes) or
                any(source.count(route) != 1 for route in routes) for source in (canonical, prepared))):
        raise ValueError(f'Canonical observed box bounds {entry} or its routes changed')
    expected = original
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared observed box bounds {entry} changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_observed_inline_sphere_bounds::{invoke};\n}}')
    return prepared.replace(current, wrapper, 1), {
        entry: dict(owner=OWNER, original_body_sha256=pin, observation_sites=sites,
                    literal_callbacks=literal, reference_body_retained=False, **handoff),
    }
