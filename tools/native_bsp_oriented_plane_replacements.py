"""Bind the observed TU1.5 oriented plane in LiveSupport and AIFrame."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body


OWNERS = {
    'source_run_physics_live_support_tu15': ('8a4283a5b9b5ce2194eaa539bf885931d634a9c01917cf54dc8624a1f0fd90a1', 7),
    'source_run_ai_frame_tu15': ('b9829c71b690972ad8e3f5d25ae44d3144669a1e56c34a74743e9c5cdb7ad0ca', 3),
}


def install(canonical, prepared, owner, *, literal):
    from specialize_native_operands import CALL, CASE, MAPPING, group_literal_stack_pops

    pin, calls = OWNERS[owner]
    entry = '14ce30'
    raw = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    if digest(raw) != pin or len(CALLBACK.findall(raw)) != 37:
        raise ValueError(f'Canonical oriented plane changed in {owner}')
    if canonical.count('run_14ce30(s);') != calls or prepared.count('run_14ce30(s);') > calls:
        raise ValueError(f'Oriented plane callers changed in {owner}')
    if prepared.count('case 0x14ce30u:run_14ce30(s);break;') != 1:
        raise ValueError(f'Oriented plane public route changed in {owner}')
    expected = raw
    if owner == 'source_run_ai_frame_tu15':
        mapping, = MAPPING.finditer(canonical)
        slots = dict(CASE.findall(mapping['cases']))
        if any(slots.get(match[1]) != match[1] for match in CALL.finditer(raw)):
            raise ValueError('Oriented plane AIFrame operand is relocated')
        if literal:
            expected = CALL.sub(lambda match: match[1]+'u', expected)
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared oriented plane changed in {owner}: {digest(current)}')

    tag = 'true' if literal else 'false'
    replacement = (current.split('\n', 1)[0]+'\n'
                   f'    halo2::native_bsp_oriented_plane::copy<{tag}>(s);\n}}')
    return '#include "physics/runtime/native_bsp_oriented_plane.hpp"\n'+prepared.replace(current,replacement,1), {
        entry: dict(owner=owner, original_body_sha256=pin, observation_sites=37,
                    literal_callbacks=literal, reference_body_retained=False),
    }
