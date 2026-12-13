"""Bind the complete live scenery lightmap lookup to the native row scan."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body


PIN = '1b5c0b2e68f14a0acce168368956a187ac8e02373d2c616cfa33b67d0d118eb7'
ENTRY = '10f960'


def install(canonical, prepared, *, literal):
    from specialize_native_operands import group_literal_stack_pops

    raw = owner_body(canonical, ENTRY, 'WorldState')
    current = owner_body(prepared, ENTRY, 'WorldState')
    if digest(raw) != PIN or len(CALLBACK.findall(raw)) != 70:
        raise ValueError('Canonical scenery lightmap lookup changed')
    routes = ('case 0x10f960u:run_10f960(s);return;', 'case 0x10f960u:run_10f960(s);break;',
              's.push(0x10f94bu,0x10f950u);run_10f960(s);')
    if any(text.count(route) != 1 for text in (canonical, prepared) for route in routes):
        raise ValueError('Scenery lightmap lookup caller or dispatch changed')
    expected = raw
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', raw)
        expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared scenery lightmap lookup changed: {digest(current)}')

    tag = 'true' if literal else 'false'
    wrapper = (current.split('\n', 1)[0]+'\n'
               f'    halo2::native_scenery_lightmap_lookup::find<{tag}>(s);\n}}')
    return '#include "physics/runtime/native_scenery_lightmap_lookup.hpp"\n'+prepared.replace(current,wrapper,1), {
        ENTRY: dict(original_body_sha256=PIN, observation_sites=70,
                    literal_callbacks=literal, reference_body_retained=False),
    }
