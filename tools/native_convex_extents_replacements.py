"""Bind the original convex extent leaf in each configured physics provider."""

from native_bsp_contact_visit_replacements import digest, owner_body


OWNERS = {
    'source_run_physics_world_runtime': (
        'ObservedWorldState', 'e6706a68b6cf96133a22cdb590ccfb959dc4e7e183fe66b31bf449bdf3d43110', 4),
    'source_run_physics_contact_runtime': (
        'State', '9ff51645ece5ff3399ffde0d8de3e2883d59c7112353aff9c82fc329cb0a41c0', 3),
    'source_run_physics_vehicle_motion_runtime': (
        'MotionState', 'a0c2f58b9841fab026c62b37636a433f301154e9fa5656a3c3f15c50a082674e', 3),
}


def install_centered(canonical, prepared, *, literal):
    from specialize_native_operands import CALL

    entry = '303e30'
    owner = 'source_run_physics_world_runtime'
    pin = 'b9a116321aa7b05da5f3ceeeba06744591758f7130a5953b5d8bc7dbb9c5d66c'
    raw = owner_body(canonical, entry, 'ObservedWorldState')
    current = owner_body(prepared, entry, 'ObservedWorldState')
    dispatch = 'if(target==selected(0x303e30u,s.image)){run_303e30(s);return;}'
    selected_dispatch = ('if(target==(s.image==SourcePhysicsContactImage::MapPack11?'
                         '0x303e30u:0x307e30u)){run_303e30(s);return;}')
    if (digest(raw) != pin or raw.count('s.services.instruction(') != 15 or
            canonical.count(dispatch) != 1 or
            prepared.count(selected_dispatch if literal else dispatch) != 1 or
            any(text.count('run_303e30(s);') != 2 or
                text.count('case 0x303e30u:run_303e30(s);break;') != 1
                for text in (canonical, prepared))):
        raise ValueError('Canonical centered convex bounds or its routing changed')
    expected = CALL.sub(lambda match: f'({match[2]}==SourcePhysicsContactImage::MapPack11?'
                        '0x303e52u:0x307e52u)', raw) if literal else raw
    if current != expected:
        raise ValueError(f'Prepared centered convex bounds changed: {digest(current)}')

    body = (current.split('\n', 1)[0] + '\n'
            '    halo2::native_convex_extents::calculate_centered(s, run_1d1c00);\n}')
    return prepared.replace(current, body, 1), {
        entry: dict(owner=owner, original_body_sha256=pin, observation_sites=15,
                    literal_callbacks=False, reference_body_retained=False),
    }


def install(canonical, prepared, *, literal):
    from specialize_native_operands import CALL, INSTRUCTION

    owner, = (name for name in OWNERS if f'void {name}(' in canonical)
    state, pin, calls = OWNERS[owner]
    raw = owner_body(canonical, '1d1c00', state)
    current = owner_body(prepared, '1d1c00', state)
    if digest(raw) != pin or raw.count('s.services.instruction(') != 61:
        raise ValueError(f'Canonical convex extent changed in {owner}')
    if any(text.count('run_1d1c00(s);') != calls for text in (canonical, prepared)):
        raise ValueError(f'Convex extent callers changed in {owner}')

    relocated = state == 'ObservedWorldState'
    expected = raw
    if literal:
        addresses = {'0x45cac0': '0x461950', '0x418ae0': '0x461960'}
        expected = CALL.sub(lambda m: f'({m[2]}==SourcePhysicsContactImage::MapPack11?{m[1]}u:{addresses[m[1]]}u)', expected)
        expected = INSTRUCTION.sub(r's.instruction_literal(\1);', expected)
    if current != expected:
        raise ValueError(f'Prepared convex extent changed in {owner}: {digest(current)}')

    token = {True: 'true', False: 'false'}
    body = (current.split('\n', 1)[0] + '\n'
            f'    halo2::native_convex_extents::calculate<{token[literal]}, {token[relocated]}>(s);\n}}')
    prepared = '#include "physics/runtime/native_convex_extents.hpp"\n' + prepared.replace(current, body, 1)
    entries = {
        '1d1c00': dict(owner=owner, original_body_sha256=pin, observation_sites=61,
                      literal_callbacks=literal and not relocated, reference_body_retained=False),
    }
    if relocated:
        prepared, centered = install_centered(canonical, prepared, literal=literal)
        entries.update(centered)
    return prepared, entries
