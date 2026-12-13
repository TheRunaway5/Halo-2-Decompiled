"""Bind the authenticated TU1.5 spatial marker filter."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body


def install(canonical, prepared, *, literal):
    entry = '1a8850'
    pin = 'cac4f432dd811f8c8fed9f551c7c2ae5257a3719d683b611a06b85f2beec7a93'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    routes = ('case 0x1a8850u:run_1a8850(s);break;', 'case 0x1a8850u:run_1a8850(s);return;',
              's.push(0x1a665bu,0x1a6660u);run_1a8850(s);',
              's.push(0x1a667cu,0x1a6681u);run_1a8850(s);')
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 101 or
            any(text.count('run_1a8850(s);') != len(routes) or
                any(text.count(route) != 1 for route in routes) for text in (canonical, prepared))):
        raise ValueError('Canonical spatial marker filter or its routing changed')
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    if literal:
        from specialize_native_operands import group_literal_stack_pops
        expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared spatial marker filter changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_tu15_spatial_marker_filter::query<{str(literal).lower()}>(s);\n}}')
    include = '#include "physics/runtime/native_tu15_spatial_marker_filter.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner='source_run_physics_live_support_tu15', original_body_sha256=pin,
                    observation_sites=101, literal_callbacks=literal, reference_body_retained=False),
    }
