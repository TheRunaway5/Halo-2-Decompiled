"""Bind the source-authenticated LiveSupport object physics disconnect."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body


def bind_component_removal(canonical, prepared, *, literal):
    from specialize_native_operands import group_literal_stack_pops

    entry = '1d9510'
    pin = '3c2e85a12ec513b2f4ca2c958b1ae625552d63bc661f3f430948c991b2cb8db3'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    if digest(original) != pin or len(CALLBACK.findall(original)) != 218:
        raise ValueError('Canonical component removal changed')
    public = 'case 0x1d9510u:run_1d9510(s);break;'
    dispatch = 'case 0x1d9510u:run_1d9510(s);return;'
    callers = {'ba8a6': 'ba8ab', '1cc35a': '1cc35f', '1ccd94': '1ccd99',
               '1d7ca8': '1d7cad', '1d9019': '1d901e', '1dc290': '1dc295'}
    if (canonical.count('run_1d9510(s);') != 8 or prepared.count('run_1d9510(s);') != 7 or
            any(text.count(route) != 1 for text in (canonical, prepared) for route in (public, dispatch)) or
            any(canonical.count(f's.push(0x{site}u,0x{resume}u);run_1d9510(s);') != 1
                for site, resume in callers.items()) or
            'disconnect_physics<' not in prepared or '(s, run_1d9510);' not in prepared):
        raise ValueError('Component removal caller routes changed')
    expected = original
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared component removal changed: {digest(current)}')

    wrapper = (current.split('\n', 1)[0] + '\n'
        f'    halo2::native_tu15_component_removal::remove<{str(literal).lower()}>(s,\n'
        '        [](auto &child, std::uint32_t target, std::uint32_t site) {\n'
        '            switch (site) {\n'
        '                case 0x1d9570u: run_315d60(child); return;\n'
        '                case 0x1d95a2u: run_315da0(child); return;\n'
        '                case 0x1d97c8u: case 0x1d97deu: run_318680(child); return;\n'
        '                default: dispatch(child, target, site, false); return;\n'
        '            }\n'
        '        });\n}')
    include = '#include "physics/runtime/native_tu15_component_removal.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), dict(
        owner='source_run_physics_live_support_tu15', original_body_sha256=pin,
        observation_sites=218, literal_callbacks=literal, reference_body_retained=False,
        caller_sites=callers,
        child_sites={'1d953a':'316aa0', '1d9570':'315d60', '1d9587':'virtual shape kind',
                     '1d95a2':'315da0', '1d95c0':'3198a0', '1d95c5':'282c10',
                     '1d96c6':'bbbc0', '1d9768':'22d0a0', '1d9796':'virtual array release',
                     '1d97c8':'318680', '1d97de':'318680'},
    )


def bind_listener_removals(canonical, prepared, *, literal):
    from specialize_native_operands import group_literal_stack_pops

    entries = {
        '315d60': ('487f03984ff5e58b49b943e46b704e9b1a114a7616533c6b9b31be692a7b8d66', 0x70, 3, '1d9570'),
        '315da0': ('877c2340b50146612cbb6b4697f69a50d1781bc8a0077e4cf7bc0644eb0c11f5', 0x60, 4, '1d95a2'),
    }
    result = {}
    for entry, (pin, offset, count, site) in entries.items():
        original = owner_body(canonical, entry, 'WorldState')
        current = owner_body(prepared, entry, 'WorldState')
        public = f'case 0x{entry}u:run_{entry}(s);break;'
        dispatch = f'case 0x{entry}u:run_{entry}(s);return;'
        caller = f's.push(0x{site}u,0x{int(site, 16)+5:x}u);run_{entry}(s);'
        if (digest(original) != pin or len(CALLBACK.findall(original)) != 25 or
                canonical.count(f'run_{entry}(s);') != count or canonical.count(caller) != 1 or
                any(text.count(route) != 1 for text in (canonical, prepared) for route in (public, dispatch)) or
                prepared.count(f'case 0x{site}u: run_{entry}(child); return;') != 1):
            raise ValueError(f'Canonical listener removal or callers changed at {entry}')
        expected = original
        if literal:
            expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
            expected, _ = group_literal_stack_pops(expected)
        if current != expected:
            raise ValueError(f'Prepared listener removal changed at {entry}: {digest(current)}')
        wrapper = (current.split('\n', 1)[0] + '\n'
                   '    halo2::native_tu15_component_removal::remove_listener'
                   f'<{str(literal).lower()}, 0x{entry}u, 0x{offset:x}u>(s);\n}}')
        prepared = prepared.replace(current, wrapper, 1)
        result[entry] = dict(owner='source_run_physics_live_support_tu15', original_body_sha256=pin,
                             observation_sites=25, literal_callbacks=literal, reference_body_retained=False)
    return prepared, result


def install(canonical, prepared, *, literal):
    entry = 'ba870'
    pin = 'eeb45d6b75b05e181fcba4625106532a8ec3052ee5dca0ef93bf154484262980'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    callers = {'bb51d': 'bb522', 'e3c8e': 'e3c93', '10f846': '10f84b'}
    routes = [f'case 0x{entry}u:run_{entry}(s);{action};' for action in ('break', 'return')]
    routes.extend(f's.push(0x{site}u,0x{returned}u);run_{entry}(s);' for site, returned in callers.items())
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 19 or
            's.push(0xba8a6u,0xba8abu);run_1d9510(s);' not in original or
            any(text.count(f'run_{entry}(s);') != len(routes) or
                any(text.count(route) != 1 for route in routes) for text in (canonical, prepared))):
        raise ValueError('Canonical object physics disconnect or its routing changed')
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    if current != expected:
        raise ValueError(f'Prepared object physics disconnect changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
               '    halo2::native_object_disconnect_detail::disconnect_physics'
               f'<{str(literal).lower()}>(s, run_1d9510);\n}}')
    include = '#include "physics/runtime/native_tu15_object_disconnect.hpp"\n'
    if include not in prepared:
        prepared = include + prepared
    prepared = prepared.replace(current, wrapper, 1)
    prepared, component = bind_component_removal(canonical, prepared, literal=literal)
    prepared, listener_entries = bind_listener_removals(canonical, prepared, literal=literal)
    return prepared, {
        entry: dict(owner='source_run_physics_live_support_tu15', original_body_sha256=pin,
                    observation_sites=19, literal_callbacks=literal, reference_body_retained=False),
        '1d9510': component,
        **listener_entries,
    }
