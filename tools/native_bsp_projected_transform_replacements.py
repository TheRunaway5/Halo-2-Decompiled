"""Bind the projected sweep descriptor in LiveSupport and MapWorldSupport."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body


OWNERS = {
    'source_run_physics_live_support_tu15': '4ddd2004e89d31222c62157ec2debefca263ccebaa727938e10469c10d956419',
    'source_run_map_world_support_tu15': '6249262e8cb1b4c62cabb088dec2635c2a530c6c17ecd2c1e1d6f284ef4b7a44',
}


def install(canonical, prepared, *, literal):
    from specialize_native_operands import CALL, CASE, MAPPING, group_literal_stack_pops

    owner, = (name for name in OWNERS if f'void {name}(' in canonical)
    live = owner == 'source_run_physics_live_support_tu15'
    entry = '180830'
    raw = owner_body(canonical, entry, 'WorldState')
    body = owner_body(prepared, entry, 'WorldState')
    if digest(raw) != OWNERS[owner] or len(CALLBACK.findall(raw)) != 230:
        raise ValueError(f'Canonical projected sweep transform changed in {owner}')

    expected = raw
    if not live:
        mapping, = MAPPING.finditer(canonical)
        addresses = dict(CASE.findall(mapping['cases']))
        if any(addresses.get(operand) != operand for operand, _ in CALL.findall(raw)):
            raise ValueError(f'Projected sweep transform operands changed in {owner}')
        if literal:
            expected = CALL.sub(lambda match: match[1] + 'u', expected)
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        if live:
            expected, _ = group_literal_stack_pops(expected)
    if expected != body:
        raise ValueError(f'Prepared projected sweep transform changed in {owner}: {digest(body)}')

    public = 'case 0x180830u:run_180830(s);break;'
    child = ('s.push(0x1808a6u,0x1808abu);run_123210(s);' if live else
             's.push(0x1808a6u,selected(0x1808abu,s.image));dispatch(s,target,0x1808a6u,false);')
    if (canonical.count(public) != 1 or prepared.count(public) != 1 or
            canonical.count('run_180830(s);') != 4 or prepared.count('run_180830(s);') != 4 or
            raw.count(child) != 1 or not all(f's.push(0x{pc}u,' in canonical for pc in ('182b49', '183874'))):
        raise ValueError(f'Projected sweep transform routes changed in {owner}')

    call = 'run_123210(child);' if live else 'dispatch(child, 0x123210u, 0x1808a6u, false);'
    replacement = (body.split('\n', 1)[0] + '\n'
        f'    halo2::native_bsp_projected_transform::run<{str(literal).lower()}>(s,\n'
        f'        [](auto &child) {{ {call} }});\n}}')
    include = '#include "physics/runtime/native_bsp_projected_transform.hpp"\n'
    return include + prepared.replace(body, replacement, 1), {
        entry: dict(owner=owner, original_body_sha256=OWNERS[owner], observation_sites=230,
                    caller_sites=['182b49', '183874'], child_site='1808a6', child='123210',
                    child_route='local' if live else 'dispatch', literal_callbacks=literal,
                    reference_body_retained=False),
    }
