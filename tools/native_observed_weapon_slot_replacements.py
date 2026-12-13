"""Bind the source-authenticated LiveSupport weapon-slot kernels."""

import re

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body


ENTRY = 'd04d0'
OWNER = 'source_run_physics_live_support_tu15'
BODY_SHA256 = '00b08daf5e88561ef04c69c2cb525698db6dccfddcd0ad20db283e2797e75bbe'
INCLUDE = '#include "physics/runtime/native_observed_weapon_slot.hpp"\n'


def install_object_node(canonical, prepared, *, literal):
    entry = 'bac00'
    pin = '2f6181562d97688dc9a82ed07b74ebc8902bbeffdaeb5f769a83b053324c0f7d'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    callers = {'becef':'becf4', 'bf277':'bf27c', 'c1b0e':'c1b13', 'e7473':'e7478',
               'fab71':'fab76', 'fb2f4':'fb2f9', '1140ee':'1140f3', '18f259':'18f25e'}
    routes = ('case 0xbac00u:run_bac00(s);break;', 'case 0xbac00u:run_bac00(s);return;')
    direct = [f's.push(0x{site}u,0x{resume}u);run_bac00(s);' for site, resume in callers.items()]
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 11 or
            canonical.count('run_bac00(s);') != len(routes) + len(direct) or
            any(canonical.count(route) != 1 for route in (*routes, *direct)) or
            any(prepared.count(route) != 1 for route in (*routes, *direct[4:6]))):
        raise ValueError('Canonical object node lookup or its routes changed')
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    if current != expected:
        raise ValueError(f'Prepared object node lookup changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_observed_weapon_slot::object_node<{str(literal).lower()}>(s);\n}}')
    return prepared.replace(current, wrapper, 1), {
        entry: dict(owner=OWNER, original_body_sha256=pin, observation_sites=11,
                    literal_callbacks=literal, reference_body_retained=False, caller_sites=callers),
    }


def install_action_route(canonical, prepared, *, literal):
    entry = 'd7fb0'
    pin = 'ea1a4e6228ef0146cd82713d0792dcf4f8c299e2f00b1c279f5146279481f69e'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    routes = ('case 0xd7fb0u:run_d7fb0(s);break;', 'case 0xd7fb0u:run_d7fb0(s);return;',
              's.push(0xd76c3u,0xd76c8u);run_d7fb0(s);')
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 26 or
            any(text.count('run_d7fb0(s);') != len(routes) or
                any(text.count(route) != 1 for route in routes) for text in (canonical, prepared))):
        raise ValueError('Canonical weapon action route changed')
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    if current != expected:
        raise ValueError(f'Prepared weapon action route changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_observed_weapon_slot::action_route<{str(literal).lower()}>(s);\n}}')
    return prepared.replace(current, wrapper, 1), {
        entry: dict(owner=OWNER, original_body_sha256=pin, observation_sites=26,
                    literal_callbacks=literal, reference_body_retained=False),
    }


def install_action_basis(canonical, prepared, *, literal):
    entries = {
        '120920': ('772867d8aafbc28db26362c226d390c391be1cf641142ab60d1c9990922ea1e6', 25,
                   {'d76bc': 'd76c1', '15d5ec': '15d5f1'}, 'extract', ', run_1447e0'),
        '1447e0': ('5beb528c43778807947b7176f3bf4cc64b618aefb60522c9b66fbda9cfbe7282', 74,
                   {'120933': '120938'}, 'build', ''),
    }
    changes, results = {}, {}
    for entry, (pin, count, callers, operation, child) in entries.items():
        original = owner_body(canonical, entry, 'WorldState')
        current = owner_body(prepared, entry, 'WorldState')
        routes = [f'case 0x{entry}u:run_{entry}(s);{action};' for action in ('break', 'return')]
        routes.extend(f's.push(0x{site}u,0x{resume}u);run_{entry}(s);' for site, resume in callers.items())
        if (digest(original) != pin or len(CALLBACK.findall(original)) != count or
                any(text.count(f'run_{entry}(s);') != len(routes) or
                    any(text.count(route) != 1 for route in routes) for text in (canonical, prepared))):
            raise ValueError(f'Canonical Euler basis body or caller changed at {entry}')
        expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
        if current != expected:
            raise ValueError(f'Prepared Euler basis body changed at {entry}: {digest(current)}')
        changes[current] = (current.split('\n', 1)[0] + '\n'
            f'    halo2::native_tu15_euler_basis::{operation}<{str(literal).lower()}>(s{child});\n}}')
        results[entry] = dict(owner=OWNER, original_body_sha256=pin, observation_sites=count,
                              literal_callbacks=literal, reference_body_retained=False, caller_sites=callers)
    for original, wrapper in changes.items():
        prepared = prepared.replace(original, wrapper, 1)
    return '#include "physics/runtime/native_tu15_euler_basis.hpp"\n' + prepared, results


def install_effect_action(canonical, prepared, *, literal):
    from specialize_native_operands import group_literal_stack_pops

    entry = 'd75a0'
    pin = '815c73f0998464987704b1160cfa5d180d47b4e89160475ed55ec5dcbcbb57e4'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    routes = ('case 0xd75a0u:run_d75a0(s);break;', 'case 0xd75a0u:run_d75a0(s);return;',
              's.push(0xc1182u,0xc1187u);run_d75a0(s);')
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 157 or
            any(text.count('run_d75a0(s);') != len(routes) or
                any(text.count(route) != 1 for route in routes) for text in (canonical, prepared))):
        raise ValueError('Canonical effect action or caller changed')
    expected = original
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared effect action changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
        f'    halo2::native_tu15_effect_action::apply<{str(literal).lower()}>(s,\n'
        '        [](auto &active, std::uint32_t target) {\n'
        '            switch (target) {\n'
        '                case 0xb9960u: run_b9960(active); return;\n'
        '                case 0x120920u: run_120920(active); return;\n'
        '                case 0xd7fb0u: run_d7fb0(active); return;\n'
        '                case 0x1346c0u: run_1346c0(active); return;\n'
        '            }\n'
        '        }, canonical_branch);\n}')
    include = '#include "physics/runtime/native_tu15_effect_action.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner=OWNER, original_body_sha256=pin, observation_sites=157,
                    literal_callbacks=literal, reference_body_retained=False, caller_site='c1182',
                    child_sites={'d767b': 'b9960', 'd76bc': '120920', 'd76c3': 'd7fb0', 'd7706': '1346c0'}),
    }


def install_entity_dirty(canonical, prepared, *, literal):
    entry = 'b7e50'
    pin = '1cd8792f47a7097da583685648e75414545170092bc806b27be78dc59b6a4359'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    routes = ('case 0xb7e50u:run_b7e50(s);break;', 'case 0xb7e50u:run_b7e50(s);return;',
              's.push(0xd0f52u,0xd0f57u);run_b7e50(s);')
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 22 or
            canonical.count('run_b7e50(s);') != 31 or
            any(text.count(route) != 1 for text in (canonical, prepared) for route in routes)):
        raise ValueError('Canonical LiveSupport entity dirty route changed')
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    if current != expected:
        raise ValueError(f'Prepared LiveSupport entity dirty body changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_observed_weapon_slot::mark_attached_dirty<{str(literal).lower()}>(s);\n}}')
    return prepared.replace(current, wrapper, 1), {
        entry: dict(owner=OWNER, original_body_sha256=pin, observation_sites=22,
                    literal_callbacks=literal, reference_body_retained=False),
    }


def install_sequence(canonical, prepared, *, literal):
    entry = 'd0ef0'
    pin = '2b0aada6f6ab72aacf15f82b558c5c4500a6cbfedd023e6f7584bd4dea2dccb4'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    callers = {'cf49b': 'cf4a0', 'cfa60': 'cfa65', 'd100f': 'd1014', 'd12e8': 'd12ed'}
    routes = [f'case 0x{entry}u:run_{entry}(s);{action};' for action in ('break', 'return')]
    routes.extend(f's.push(0x{site}u,0x{returned}u);run_{entry}(s);' for site, returned in callers.items())
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 29 or
            any(text.count(f'run_{entry}(s);') != len(routes) or
                any(text.count(route) != 1 for route in routes) for text in (canonical, prepared))):
        raise ValueError('Canonical weapon slot sequence or its routing changed')
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    if current != expected:
        raise ValueError(f'Prepared weapon slot sequence changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_observed_weapon_slot::advance_sequence<{str(literal).lower()}>(s, run_b7e50);\n}}')
    return prepared.replace(current, wrapper, 1), {
        entry: dict(owner=OWNER, original_body_sha256=pin, observation_sites=29,
                    literal_callbacks=literal, reference_body_retained=False),
    }


def install_selection(canonical, prepared, *, literal):
    entry = 'd0390'
    pin = '536af843b1ae067823a1684b14e10b8a4cfa3a0405681e047e4eebe72e638941'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    callers = {'cf888': 'cf88d', 'd0ed5': 'd0eda', 'd131c': 'd1321', 'ecfb9': 'ecfbe'}
    routes = [f'case 0x{entry}u:run_{entry}(s);{action};' for action in ('break', 'return')]
    routes.extend(f's.push(0x{site}u,0x{returned}u);run_{entry}(s);' for site, returned in callers.items())
    child = 's.push(0xd040du,0xd0412u);run_cfb80(s);'
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 92 or
            child not in original or any(text.count(f'run_{entry}(s);') != len(routes) or
                any(text.count(route) != 1 for route in routes) for text in (canonical, prepared))):
        raise ValueError('Canonical weapon slot selection or its routing changed')
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    if literal:
        from specialize_native_operands import group_literal_stack_pops
        expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared weapon slot selection changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_observed_weapon_slot::select_slot<{str(literal).lower()}>(s, run_cfb80);\n}}')
    return prepared.replace(current, wrapper, 1), {
        entry: dict(owner=OWNER, original_body_sha256=pin, observation_sites=92,
                    literal_callbacks=literal, reference_body_retained=False),
    }


def install_equip_match(canonical, prepared, *, literal):
    entry = '1123b0'
    pin = '016155dad7f5a8851b83a3cfff3f3d44cda2c23c05fe215fdd1d1496f82dec9d'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    routes = ('case 0x1123b0u:run_1123b0(s);break;', 'case 0x1123b0u:run_1123b0(s);return;',
              's.push(0xcfc64u,0xcfc69u);run_1123b0(s);', 's.push(0xead85u,0xead8au);run_1123b0(s);')
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 27 or
            any(text.count('run_1123b0(s);') != len(routes) or
                any(text.count(route) != 1 for route in routes) for text in (canonical, prepared))):
        raise ValueError('Canonical weapon equip label match or its routing changed')
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    if current != expected:
        raise ValueError(f'Prepared weapon equip label match changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_observed_weapon_slot::equip_label_matches<{str(literal).lower()}>(s, run_1d46a0);\n}}')
    return prepared.replace(current, wrapper, 1), {
        entry: dict(owner=OWNER, original_body_sha256=pin, observation_sites=27,
                    literal_callbacks=literal, reference_body_retained=False),
    }


def install_eligibility(canonical, prepared, *, literal):
    entry = 'cfb80'
    pin = '2ac96ebcc52eb80b3f0f9c211cb4a2fb1cec67781a95a031babc93204828b0ba'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    callers = {'cf60e': 'cf613', 'cfca5': 'cfcaa', 'd040d': 'd0412', 'eafe3': 'eafe8', 'eca05': 'eca0a'}
    routes = [f'case 0x{entry}u:run_{entry}(s);{action};' for action in ('break', 'return')]
    routes.extend(f's.push(0x{site}u,0x{returned}u);run_{entry}(s);' for site, returned in callers.items())
    child = 's.push(0xcfc64u,0xcfc69u);run_1123b0(s);'
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 81 or child not in original or
            any(text.count(f'run_{entry}(s);') != len(routes) or
                any(text.count(route) != 1 for route in routes) for text in (canonical, prepared))):
        raise ValueError('Canonical weapon eligibility or its routing changed')
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    if literal:
        from specialize_native_operands import group_literal_stack_pops
        expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared weapon eligibility changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_observed_weapon_slot::weapon_eligible<{str(literal).lower()}>(s, run_1123b0);\n}}')
    return prepared.replace(current, wrapper, 1), {
        entry: dict(owner=OWNER, original_body_sha256=pin, observation_sites=81,
                    literal_callbacks=literal, reference_body_retained=False),
    }


def install_removal(canonical, prepared, *, literal, combat_action=False):
    entry = 'd1220'
    owner = 'source_run_combat_action_tu15' if combat_action else OWNER
    pin = ('c357b54693e72e342c6e407ef3f04d737abeaf132a6a43441571a3d72bfc8e38'
           if combat_action else '1ac9c5744ba6344efda37cfdca2b89612fcad301715996ca64e7c4032a000314')
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    children = {'d12d9': ('d12de', 'b7e50'), 'd12e8': ('d12ed', 'd0ef0'), 'd131c': ('d1321', 'd0390')}
    public = 'case 0xd1220u:run_d1220(s);break;'
    dispatch = ('if(target==selected(0xd1220u,s.image)){run_d1220(s);return;}'
                if combat_action else 'case 0xd1220u:run_d1220(s);return;')
    prepared_dispatch = (dispatch.replace('selected(0xd1220u,s.image)', '0xd1220u')
                         if combat_action and literal else dispatch)
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 103 or
            any(text.count('run_d1220(s);') != 2 or text.count(public) != 1 or text.count(route) != 1
                for text, route in ((canonical, dispatch), (prepared, prepared_dispatch)))):
        raise ValueError('Canonical weapon removal or its routing changed')
    if combat_action:
        constants = set(re.findall(r'selected\((0x[0-9a-f]+u),s.image\)', original))
        if len(constants) != 34 or any(set(re.findall(rf'case {key}:return (0x[0-9a-f]+u)', canonical)) != {key}
                                       for key in constants):
            raise ValueError('Canonical CombatAction weapon removal image operands changed')
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    if literal and combat_action:
        expected = re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', r'\1', expected)
    elif literal:
        from specialize_native_operands import group_literal_stack_pops
        expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared weapon removal changed: {digest(current)}')
    child_route = ('dispatch(active, target, site, false);' if combat_action else
                   'switch (target) {\n'
                   '            case 0xb7e50u: run_b7e50(active); break;\n'
                   '            case 0xd0ef0u: run_d0ef0(active); break;\n'
                   '            case 0xd0390u: run_d0390(active); break;\n'
                   '            }')
    site = 'auto site' if combat_action else 'auto'
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_observed_weapon_slot::remove_weapon<{str(literal).lower()}>(s,\n'
               f'        [](auto &active, {site}, auto target) {{\n'
               f'            {child_route}\n'
               '        });\n}')
    if combat_action:
        prepared = INCLUDE + prepared
    return prepared.replace(current, wrapper, 1), {
        entry: dict(owner=owner, original_body_sha256=pin, observation_sites=103, child_sites=children,
                    literal_callbacks=literal, reference_body_retained=False),
    }


def install(canonical, prepared, *, literal):
    original = owner_body(canonical, ENTRY, 'WorldState')
    current = owner_body(prepared, ENTRY, 'WorldState')
    direct = 's.push(0xea69fu,0xea6a4u);run_d04d0(s);'
    public = 'case 0xd04d0u:run_d04d0(s);break;'
    dispatch = 'case 0xd04d0u:run_d04d0(s);return;'
    if (digest(original) != BODY_SHA256 or len(CALLBACK.findall(original)) != 12 or
            INCLUDE in prepared or any(text.count('run_d04d0(s);') != 3 or
                any(text.count(route) != 1 for route in (direct, public, dispatch))
                for text in (canonical, prepared))):
        raise ValueError('Canonical weapon-slot ordinal or its routing changed')
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    if current != expected:
        raise ValueError(f'Prepared weapon-slot ordinal changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_observed_weapon_slot::ordinal<{str(literal).lower()}>(s);\n}}')
    prepared, dirty = install_entity_dirty(canonical, prepared, literal=literal)
    prepared, sequence = install_sequence(canonical, prepared, literal=literal)
    prepared, equip_match = install_equip_match(canonical, prepared, literal=literal)
    prepared, eligibility = install_eligibility(canonical, prepared, literal=literal)
    prepared, selection = install_selection(canonical, prepared, literal=literal)
    prepared, removal = install_removal(canonical, prepared, literal=literal)
    prepared, action = install_action_route(canonical, prepared, literal=literal)
    prepared, basis = install_action_basis(canonical, prepared, literal=literal)
    prepared, effect = install_effect_action(canonical, prepared, literal=literal)
    prepared, object_node = install_object_node(canonical, prepared, literal=literal)
    return INCLUDE + prepared.replace(current, wrapper, 1), {
        **dirty,
        **sequence,
        **equip_match,
        **eligibility,
        **selection,
        **removal,
        **action,
        **basis,
        **effect,
        **object_node,
        ENTRY: dict(owner=OWNER, original_body_sha256=BODY_SHA256, observation_sites=12,
                    literal_callbacks=literal, reference_body_retained=False),
    }
