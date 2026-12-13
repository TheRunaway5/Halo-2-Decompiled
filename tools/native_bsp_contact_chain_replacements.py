"""Bind the two observed BSP contact-chain implementations."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body


OWNERS = {
    'source_run_physics_live_support_tu15': 'db430596fbc3265811e0ad17747b667258b831d3299e8d91f0913969bb836dce',
    'source_run_map_world_support_tu15': 'f3bd2222a785121a7ea7b560ee9345428395b3a7d401fc98da645368428e91de',
}
CLONE_OWNERS = {
    'source_run_physics_live_support_tu15': '8a5ebb7f65828e7e2cdcc1095371db6d16ee9e31e69968c9c5662746e869cbca',
    'source_run_map_world_support_tu15': 'ea00fbea9f4aff065a2fd26442a58a2e25179694d49e2014c44805383df3cc31',
}
INSERT_OWNERS = {
    'source_run_physics_live_support_tu15': '5771a022d8bfc0dfb8440c880567ff55d7f266cc21d10f8d186e02d811023f99',
    'source_run_map_world_support_tu15': 'c075f50673d1f275f5743910a400292160d7f5cd2c4bc1ae34fb5e1f584b9eaa',
}
CREATE_OWNERS = {
    'source_run_physics_live_support_tu15': '8c8ccee3b269f511538e4afa3e16938f5baa4e947152af725fe9d5d38b3c0670',
    'source_run_map_world_support_tu15': '93bfe8967bf1a1901e8260f09d8ab57b02e3a4fec0af191792527754ce3bfd0e',
}
TRIM_OWNERS = {
    'source_run_physics_live_support_tu15': '9b330c1d8661099179986cf648e27ee41234ed04db871c9c36d6bf25d3bac394',
    'source_run_map_world_support_tu15': 'a5bcab55cf18396a7226fe09492a2588cfd1713292c7752d9f60348fa8cd938f',
}
SCENARIO_OWNERS = {
    'source_run_physics_live_support_tu15': '7ee3de302be609057c03c2b793d813a8b1c603620a3b9306b0cd2844882733b9',
    'source_run_map_world_support_tu15': 'ee9f1f4a78aba4105d8fe619a7350541c4dbdc77b46e6507038f35cab7e28788',
}


def bind_scenario_vector(canonical, prepared, *, owner, live, literal):
    from specialize_native_operands import CALL, CASE, MAPPING, group_literal_stack_pops

    entry = 'd6d10'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    if digest(original) != SCENARIO_OWNERS[owner] or len(CALLBACK.findall(original)) != 31:
        raise ValueError(f'Canonical scenario contact vector changed in {owner}')
    expected = original
    if not live:
        mapping, = MAPPING.finditer(canonical)
        addresses = dict(CASE.findall(mapping['cases']))
        operands = {address for address, _ in CALL.findall(original)} | {'0xd6d10', '0x183e5f'}
        if any(addresses.get(address) != address for address in operands):
            raise ValueError(f'Scenario contact vector operands changed in {owner}')
        if literal:
            expected = CALL.sub(lambda match: match[1] + 'u', expected)
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        if live:
            expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared scenario contact vector changed in {owner}: {digest(current)}')
    target = '0xd6d10u' if live or literal else 'selected(0xd6d10u,s.image)'
    dispatch = ('case 0xd6d10u:run_d6d10(s);return;' if live else
                f'if(target=={target}){{run_d6d10(s);return;}}')
    resume = '0x183e5fu' if live or literal else 'selected(0x183e5fu,s.image)'
    routes = (dispatch, 'case 0xd6d10u:run_d6d10(s);break;', f's.push(0x183e5au,{resume});run_d6d10(s);')
    if prepared.count('run_d6d10(s);') != 3 or any(prepared.count(route) != 1 for route in routes):
        raise ValueError(f'Scenario contact vector caller routes changed in {owner}')
    wrapper = (current.split('\n', 1)[0] + '\n'
        f'    halo2::native_bsp_contact_scenario_vector::load<{str(literal).lower()}>(s,\n'
        '        [](auto &active) { run_14d790(active); },\n'
        '        [](auto &active) { run_d3c10(active); });\n}')
    include = '#include "physics/runtime/native_bsp_contact_scenario_vector.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner=owner, original_body_sha256=SCENARIO_OWNERS[owner], observation_sites=31,
                    caller='183c10', caller_site='183e5a', child_sites={'d6d43':'14d790','d6d56':'d3c10'},
                    literal_callbacks=literal, reference_body_retained=False),
    }


def bind_trim(canonical, prepared, *, owner, live, literal):
    from specialize_native_operands import CALL, CASE, MAPPING, group_literal_stack_pops

    entry = '17fcf0'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    if digest(original) != TRIM_OWNERS[owner] or len(CALLBACK.findall(original)) != 103:
        raise ValueError(f'Canonical contact trimming changed in {owner}')
    expected = original
    if not live:
        mapping, = MAPPING.finditer(canonical)
        addresses = dict(CASE.findall(mapping['cases']))
        operands = {address for address, _ in CALL.findall(original)} | {'0x17fcf0', '0x17ff2a'}
        if any(addresses.get(address) != address for address in operands):
            raise ValueError(f'Contact trimming operands changed in {owner}')
        if literal:
            expected = CALL.sub(lambda match: match[1] + 'u', expected)
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        if live:
            expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared contact trimming changed in {owner}: {digest(current)}')

    target = '0x17fcf0u' if live or literal else 'selected(0x17fcf0u,s.image)'
    dispatch = ('case 0x17fcf0u:run_17fcf0(s);return;' if live else
                f'if(target=={target}){{run_17fcf0(s);return;}}')
    routes = (dispatch, 'case 0x17fcf0u:run_17fcf0(s);break;', 'run_17fcf0(active);')
    if (canonical.count('run_17fcf0(s);') != 3 or prepared.count('run_17fcf0(s);') != 2 or
            any(prepared.count(route) != 1 for route in routes)):
        raise ValueError(f'Contact trimming caller routes changed in {owner}')
    wrapper = (current.split('\n', 1)[0] + '\n'
        f'    halo2::native_bsp_contact_trim::trim<{str(literal).lower()}>(s);\n'
        '}')
    include = '#include "physics/runtime/native_bsp_contact_trim.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner=owner, original_body_sha256=TRIM_OWNERS[owner], observation_sites=103,
                    caller='17fe30', caller_site='17ff25',
                    literal_callbacks=literal, reference_body_retained=False),
    }


def bind_create(canonical, prepared, *, owner, live, literal):
    from specialize_native_operands import CALL, CASE, MAPPING, group_literal_stack_pops

    entry = '17fe30'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    if digest(original) != CREATE_OWNERS[owner] or len(CALLBACK.findall(original)) != 109:
        raise ValueError(f'Canonical contact creation changed in {owner}')
    expected = original
    if not live:
        mapping, = MAPPING.finditer(canonical)
        addresses = dict(CASE.findall(mapping['cases']))
        operands = {address for address, _ in CALL.findall(original)} | {'0x17fe30', '0x183dec'}
        if any(addresses.get(address) != address for address in operands):
            raise ValueError(f'Contact creation operands changed in {owner}')
        if literal:
            expected = CALL.sub(lambda match: match[1] + 'u', expected)
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        if live:
            expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared contact creation changed in {owner}: {digest(current)}')

    target = '0x17fe30u' if live or literal else 'selected(0x17fe30u,s.image)'
    dispatch = ('case 0x17fe30u:run_17fe30(s);return;' if live else
                f'if(target=={target}){{run_17fe30(s);return;}}')
    resume = '0x183decu' if live or literal else 'selected(0x183decu,s.image)'
    routes = (dispatch, 'case 0x17fe30u:run_17fe30(s);break;', f's.push(0x183de7u,{resume});run_17fe30(s);')
    if prepared.count('run_17fe30(s);') != 3 or any(prepared.count(route) != 1 for route in routes):
        raise ValueError(f'Contact creation caller routes changed in {owner}')

    allocate = '            if (target == 0x16e6a0u) { run_16e6a0(active); return; }\n' if live else ''
    wrapper = (current.split('\n', 1)[0] + '\n'
        f'    halo2::native_bsp_contact_create::create<{str(literal).lower()}>(s,\n'
        '        [](auto &active, std::uint32_t target, std::uint32_t site) {\n'
        f'{allocate}'
        '            if (target == 0x17fcf0u) { run_17fcf0(active); return; }\n'
        '            if (target == 0x17fc90u) { run_17fc90(active); return; }\n'
        '            dispatch(active, target, site, false);\n'
        '        });\n}')
    include = '#include "physics/runtime/native_bsp_contact_create.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner=owner, original_body_sha256=CREATE_OWNERS[owner], observation_sites=109,
                    caller='183c10', caller_site='183de7',
                    child_sites={'17fe40': '16e6a0', '17ff25': '17fcf0', '17ff32': '16e8a0', '17ff49': '17fc90'},
                    literal_callbacks=literal, reference_body_retained=False),
    }


def bind_insert(canonical, prepared, *, owner, live, literal):
    from specialize_native_operands import CALL, CASE, MAPPING, group_literal_stack_pops

    entry = '17fc90'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    if digest(original) != INSERT_OWNERS[owner] or len(CALLBACK.findall(original)) != 29:
        raise ValueError(f'Canonical contact insertion changed in {owner}')
    expected = original
    if not live:
        mapping, = MAPPING.finditer(canonical)
        addresses = dict(CASE.findall(mapping['cases']))
        operands = {address for address, _ in CALL.findall(original)} | {'0x17fc90', '0x17ff4e'}
        if any(addresses.get(address) != address for address in operands):
            raise ValueError(f'Contact insertion operands changed in {owner}')
        if literal:
            expected = CALL.sub(lambda match: match[1] + 'u', expected)
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        if live:
            expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared contact insertion changed in {owner}: {digest(current)}')

    target = '0x17fc90u' if live or literal else 'selected(0x17fc90u,s.image)'
    dispatch = ('case 0x17fc90u:run_17fc90(s);return;' if live else
                f'if(target=={target}){{run_17fc90(s);return;}}')
    resume = '0x17ff4eu' if live or literal else 'selected(0x17ff4eu,s.image)'
    routes = (dispatch, 'case 0x17fc90u:run_17fc90(s);break;',
              f's.push(0x17ff49u,{resume});run_17fc90(s);', 'run_17fc90(active);')
    if (canonical.count('run_17fc90(s);') != 4 or prepared.count('run_17fc90(s);') != 3 or
            any(prepared.count(route) != 1 for route in routes)):
        raise ValueError(f'Contact insertion caller routes changed in {owner}')
    wrapper = (current.split('\n', 1)[0] + '\n'
        f'    halo2::native_bsp_contact_clone::insert_head<{str(literal).lower()}>(s);\n'
        '}')
    return prepared.replace(current, wrapper, 1), {
        entry: dict(owner=owner, original_body_sha256=INSERT_OWNERS[owner], observation_sites=29,
                    callers={'17ff49': '17fe30', '18000a': '17ff90'},
                    literal_callbacks=literal, reference_body_retained=False),
    }


def bind_clone(canonical, prepared, *, owner, live, literal):
    import re

    from specialize_native_operands import CALL, CASE, MAPPING, group_literal_stack_pops

    entry = '17ff90'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    if digest(original) != CLONE_OWNERS[owner] or len(CALLBACK.findall(original)) != 43:
        raise ValueError(f'Canonical contact duplication changed in {owner}')
    expected = original
    if not live:
        mapping, = MAPPING.finditer(canonical)
        addresses = dict(CASE.findall(mapping['cases']))
        if any(addresses.get(operand) != operand for operand, _ in CALL.findall(original)):
            raise ValueError(f'Contact duplication operands changed in {owner}')
        if literal:
            expected = CALL.sub(lambda match: match[1] + 'u', expected)
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        if live:
            expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared contact duplication changed in {owner}: {digest(current)}')
    target = '0x17ff90u' if live or literal else 'selected(0x17ff90u,s.image)'
    dispatch = ('case 0x17ff90u:run_17ff90(s);return;' if live else
                f'if(target=={target}){{run_17ff90(s);return;}}')
    public = 'case 0x17ff90u:run_17ff90(s);break;'
    if (canonical.count('run_17ff90(s);') != 3 or prepared.count('run_17ff90(s);') != 2 or
            prepared.count(dispatch) != 1 or prepared.count(public) != 1 or
            len(re.findall(r'run_17ff90\(active\);', prepared)) != 1):
        raise ValueError(f'Contact duplication caller routes changed in {owner}')

    allocate = 'run_16e6a0(active);' if live else 'dispatch(active, 0x16e6a0u, 0x17ff97u, false);'
    wrapper = (current.split('\n', 1)[0] + '\n'
        f'    halo2::native_bsp_contact_clone::duplicate<{str(literal).lower()}>(s,\n'
        f'        [](auto &active) {{ {allocate} }},\n'
        '        [](auto &active) { run_17fc90(active); });\n}')
    include = '#include "physics/runtime/native_bsp_contact_clone.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner=owner, original_body_sha256=CLONE_OWNERS[owner], observation_sites=43,
                    caller='1839f0', caller_site='183aad', child_sites={'17ff97': '16e6a0', '18000a': '17fc90'},
                    literal_callbacks=literal, reference_body_retained=False),
    }


def install(canonical, prepared, *, literal):
    from specialize_native_operands import CALL, CASE, MAPPING, group_literal_stack_pops

    owner, = (name for name in OWNERS if f'void {name}(' in canonical)
    live = owner == 'source_run_physics_live_support_tu15'
    entry = '1839f0'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    if digest(original) != OWNERS[owner] or len(CALLBACK.findall(original)) != 71:
        raise ValueError(f'Canonical contact-chain body changed in {owner}')
    expected = original
    if not live:
        mapping, = MAPPING.finditer(canonical)
        addresses = dict(CASE.findall(mapping['cases']))
        addresses_used = {operand for operand, _ in CALL.findall(original)} | {'0x1839f0', '0x18464e'}
        if any(addresses.get(operand) != operand for operand in addresses_used):
            raise ValueError(f'Contact-chain operands changed in {owner}')
        if literal:
            expected = CALL.sub(lambda match: match[1] + 'u', expected)
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        if live:
            expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared contact chain changed in {owner}: {digest(current)}')

    for source, selected in ((canonical, False), (prepared, literal)):
        public = 'case 0x1839f0u:run_1839f0(s);break;'
        target = '0x1839f0u' if selected else 'selected(0x1839f0u,s.image)'
        dispatch = ('case 0x1839f0u:run_1839f0(s);return;' if live else
                    f'if(target=={target}){{run_1839f0(s);return;}}')
        resume = '0x18464eu' if live or selected else 'selected(0x18464eu,s.image)'
        caller = f's.push(0x184649u,{resume});run_1839f0(s);'
        if source.count('run_1839f0(s);') != 3 or any(source.count(route) != 1 for route in (public, dispatch, caller)):
            raise ValueError(f'Contact-chain routes changed in {owner}')

    traversal = 'run_14d0e0(active);' if live else 'dispatch(active, target, site, false);'
    wrapper = (current.split('\n', 1)[0] + '\n'
        f'    halo2::native_bsp_contact_chain::append<{str(literal).lower()}>(s,\n'
        '        [](auto &active, std::uint32_t target, std::uint32_t site) {\n'
        '            if (target == 0x17ff90u) { run_17ff90(active); return; }\n'
        f'            {traversal}\n'
        '        });\n}')
    include = '#include "physics/runtime/native_bsp_contact_chain.hpp"\n'
    prepared = include + prepared.replace(current, wrapper, 1)
    prepared, cloned = bind_clone(canonical, prepared, owner=owner, live=live, literal=literal)
    prepared, inserted = bind_insert(canonical, prepared, owner=owner, live=live, literal=literal)
    prepared, created = bind_create(canonical, prepared, owner=owner, live=live, literal=literal)
    prepared, trimmed = bind_trim(canonical, prepared, owner=owner, live=live, literal=literal)
    prepared, scenario = bind_scenario_vector(canonical, prepared, owner=owner, live=live, literal=literal)
    return prepared, {
        **cloned,
        **inserted,
        **created,
        **trimmed,
        **scenario,
        entry: dict(owner=owner, original_body_sha256=OWNERS[owner], observation_sites=71,
                    caller='183c10', caller_site='184649', child_sites={'183a48':'14d0e0','183aad':'17ff90'},
                    literal_callbacks=literal, reference_body_retained=False),
    }
