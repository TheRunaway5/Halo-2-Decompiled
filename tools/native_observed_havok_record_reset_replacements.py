"""Bind the observed Havok record reset to the shared factory kernel."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body


def install(canonical, prepared, *, literal):
    from native_factory_completion_replacements import REPLACEMENT as factory_completion
    from specialize_native_operands import group_literal_stack_pops

    entry = '1d3270'
    pin = '247f11c2256083c907eb8dabd2bbff777756cd4183e6b031b46018fa23dbbb74'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    expected = original
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        expected, _ = group_literal_stack_pops(expected)
    routes = ('case 0x1d3270u:run_1d3270(s);break;', 'case 0x1d3270u:run_1d3270(s);return;',
              's.push(0xba119u,0xba11eu);run_1d3270(s);',
              's.push(0x168c2cu,0x168c31u);run_1d3270(s);')
    raw_tail = 'if(s.services.instruction){s.services.instruction(0x1d3261u);} run_1d3270(s);return;'
    selected_tail = 's.instruction_literal(0x1d3261u); run_1d3270(s);return;'
    # The native B9B70 completion already owns BA119 in the full build. Its
    # dispatcher forwards the same WorldState as 'active' instead of 's'.
    factory_route = 'case 0x1d3270u: run_1d3270(active); return;'
    native_factory = factory_completion in prepared
    prepared_routes = routes
    if native_factory:
        prepared_routes = (*routes[:2], factory_route, routes[3])
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 61 or current != expected or
            canonical.count(raw_tail) != 1 or prepared.count(selected_tail if literal else raw_tail) != 1 or
            canonical.count('run_1d3270(s);') != 5 or any(canonical.count(r) != 1 for r in routes) or
            prepared.count('run_1d3270(s);') != (4 if native_factory else 5) or
            prepared.count('run_1d3270(active);') != int(native_factory) or
            any(prepared.count(r) != 1 for r in prepared_routes)):
        raise ValueError('Canonical Havok record reset or its routes changed')
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_observed_havok_record_reset::reset<{str(literal).lower()}>(s);\n}}')
    include = '#include "physics/runtime/native_observed_havok_record_reset.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner='source_run_physics_live_support_tu15', original_body_sha256=pin,
                    observation_sites=61, literal_callbacks=literal, reference_body_retained=False,
                    caller_sites={'ba119':'ba11e','168c2c':'168c31','1d3261':'tail'}),
    }
