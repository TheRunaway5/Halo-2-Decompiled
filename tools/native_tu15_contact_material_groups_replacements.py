"""Bind the observed LiveSupport contact material group lookup."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body


def bind(canonical, prepared, *, entry, pin, sites, callers, operation, literal):
    from specialize_native_operands import group_literal_stack_pops

    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    routes = [f'case 0x{entry}u:run_{entry}(s);{action};' for action in ('break', 'return')]
    routes.extend(f's.push(0x{site}u,0x{resume}u);run_{entry}(s);' for site, resume in callers.items())
    if (digest(original) != pin or len(CALLBACK.findall(original)) != sites or
            any(text.count(f'run_{entry}(s);') != len(routes) or
                any(text.count(route) != 1 for route in routes) for text in (canonical, prepared))):
        raise ValueError(f'Canonical contact material group entry {entry} or its routes changed')
    expected = original
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared contact material group entry {entry} changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_tu15_contact_material_groups::{operation}<{str(literal).lower()}>(s);\n}}')
    return prepared.replace(current, wrapper, 1), {
        entry: dict(owner='source_run_physics_live_support_tu15', original_body_sha256=pin,
                    observation_sites=sites, literal_callbacks=literal, reference_body_retained=False,
                    caller_sites=callers),
    }


def install(canonical, prepared, *, literal):
    prepared, groups = bind(canonical, prepared, entry='184a70',
        pin='a29d94634ee776412b3c7fe6acb0d606a4b3a20903623a1940d872e0462a1f4f',
        sites=87, callers={'e40c5':'e40ca', '1dfa9d':'1dfaa2'}, operation='build', literal=literal)
    prepared, found = bind(canonical, prepared, entry='184b90',
        pin='b8a3aeb976ddfcfe0a4c12d409c79d8342927ed6e090945fcda8fa74c6131289',
        sites=65, callers={'184a12':'184a17'}, operation='find', literal=literal)
    include = '#include "physics/runtime/native_tu15_contact_material_groups.hpp"\n'
    return include + prepared, {**groups, **found}
