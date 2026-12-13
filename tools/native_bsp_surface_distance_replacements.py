"""Bind the complete observed edge-to-plane distance in both TU1.5 providers."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body


OWNERS = {
    'source_run_physics_live_support_tu15': '946a1fb91c4a779490e462ad57a02afb5faf8fd31c02d03fb06bf453c8448048',
    'source_run_map_world_support_tu15': 'e934b0d1923304f2d4bf9bd8d67ad1eb2a314f9bbfc5a3582b832842f83fe943',
}


def install(canonical, prepared, *, literal):
    from specialize_native_operands import CALL, CASE, MAPPING, group_literal_stack_pops

    name, = (name for name in OWNERS if f'void {name}(' in canonical)
    entry = '180790'
    raw = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    if digest(raw) != OWNERS[name] or len(CALLBACK.findall(raw)) != 51:
        raise ValueError(f'Canonical surface plane distance changed in {name}')
    live_support = name == 'source_run_physics_live_support_tu15'
    if any(text.count('run_180790(s);') != 5 or text.count('case 0x180790u:run_180790(s);break;') != 1
           or text.count('case 0x180790u:run_180790(s);return;') != int(live_support)
           for text in (canonical, prepared)):
        raise ValueError(f'Surface plane distance caller changed in {name}')
    expected = raw
    if literal:
        if not live_support:
            mapping, = MAPPING.finditer(canonical)
            selected = dict(CASE.findall(mapping['cases']))
            expected = CALL.sub(lambda match: f'{selected[match[1]]}u', expected)
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        if live_support:
            expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared surface plane distance changed in {name}: {digest(current)}')
    tag = 'true' if literal else 'false'
    replacement = (current.split('\n', 1)[0] + '\n'
                   f'    halo2::native_bsp_surface_plane_distance::run<{tag}>(s);\n}}')
    return '#include "physics/runtime/native_bsp_surface_plane_distance.hpp"\n' + prepared.replace(current, replacement, 1), {
        entry: dict(owner=name, original_body_sha256=digest(raw), observation_sites=51,
                    literal_callbacks=literal, reference_body_retained=False),
    }
