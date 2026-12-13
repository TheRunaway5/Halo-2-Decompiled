"""Bind the observed packed-normal kernel in both TU1.5 providers."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body


OWNERS = {
    'source_run_physics_live_support_tu15': 'e7891f4c5f4bd5a2bf07e33f42bb04ac894687bc5f9e12cc7a085e3e29fc40be',
    'source_run_map_world_support_tu15': 'bc6b7e55fdcec309cc82eb44615da38e5998c0f7e90551048e96a4008b579b0e',
}


def install(canonical, prepared, *, literal):
    from specialize_native_operands import CALL, CASE, MAPPING, group_literal_stack_pops

    owner, = (name for name in OWNERS if f'void {name}(' in canonical)
    live = owner == 'source_run_physics_live_support_tu15'
    entry = '183af0'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    if digest(original) != OWNERS[owner] or len(CALLBACK.findall(original)) != 73:
        raise ValueError(f'Canonical BSP packed normal changed in {owner}')

    expected = original
    if not live:
        mapping, = MAPPING.finditer(canonical)
        addresses = dict(CASE.findall(mapping['cases']))
        operands = {operand for operand, _ in CALL.findall(original)} | {'0x183af0', '0x183fdd'}
        if any(addresses.get(operand) != operand for operand in operands):
            raise ValueError(f'Packed normal operands changed in {owner}')
        if literal:
            expected = CALL.sub(lambda match: match[1] + 'u', expected)
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        if live:
            expected, _ = group_literal_stack_pops(expected)
    if expected != current:
        raise ValueError(f'Prepared BSP packed normal changed in {owner}: {digest(current)}')

    for source, selected in ((canonical, False), (prepared, literal)):
        public = 'case 0x183af0u:run_183af0(s);break;'
        if live:
            dispatch = 'case 0x183af0u:run_183af0(s);return;'
        else:
            target = '0x183af0u' if selected else 'selected(0x183af0u,s.image)'
            dispatch = f'if(target=={target}){{run_183af0(s);return;}}'
        resume = '0x183fddu' if live or selected else 'selected(0x183fddu,s.image)'
        caller = f's.push(0x183fd8u,{resume});run_183af0(s);'
        if source.count('run_183af0(s);') != 3 or any(source.count(route) != 1 for route in (public, dispatch, caller)):
            raise ValueError(f'Packed normal caller or dispatch changed in {owner}')

    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_bsp_packed_normal::pack<{str(literal).lower()}>(s);\n}}')
    include = '#include "physics/runtime/native_bsp_packed_normal.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner=owner, original_body_sha256=OWNERS[owner], observation_sites=73,
                    caller='183c10', caller_site='183fd8', literal_callbacks=literal,
                    reference_body_retained=False),
    }
