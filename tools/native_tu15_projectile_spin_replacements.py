"""Bind the complete observed LiveSupport projectile math bodies."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body


def install_spin(canonical, prepared, *, literal):
    entry = 'fc9e0'
    pin = '4c2aa38c03f112837a2e4a36f889c2ca18feab0f65a493f81e5dc8ef9d10583d'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    callers = {'fac49': 'fac4e', 'fb77c': 'fb781', 'fc8b2': 'fc8b7'}
    routes = [f'case 0x{entry}u:run_{entry}(s);{action};' for action in ('break', 'return')]
    routes.extend(f's.push(0x{site}u,0x{resume}u);run_{entry}(s);' for site, resume in callers.items())
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 69 or
            any(text.count('run_fc9e0(s);') != len(routes) or
                any(text.count(route) != 1 for route in routes) for text in (canonical, prepared))):
        raise ValueError('Canonical projectile spin or its routes changed')
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    if current != expected:
        raise ValueError(f'Prepared projectile spin changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_tu15_projectile_spin::prepare<{str(literal).lower()}>(s);\n}}')
    include = '#include "physics/runtime/native_tu15_projectile_spin.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner='source_run_physics_live_support_tu15', original_body_sha256=pin,
                    observation_sites=69, literal_callbacks=literal, reference_body_retained=False,
                    caller_sites=callers),
    }


def install_surface_vector(canonical, prepared, *, literal):
    from specialize_native_operands import group_literal_stack_pops

    entry = '184c50'
    pin = 'a8cec251503301cc7a05cf66a6b2f7c15606e52e064e35a2f6b4f153c5b4a53e'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    callers = {'fb3fc': 'fb401', '18550b': '185510'}
    routes = [f'case 0x{entry}u:run_{entry}(s);{action};' for action in ('break', 'return')]
    routes.extend(f's.push(0x{site}u,0x{resume}u);run_{entry}(s);' for site, resume in callers.items())
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 62 or
            any(text.count('run_184c50(s);') != len(routes) or
                any(text.count(route) != 1 for route in routes) for text in (canonical, prepared))):
        raise ValueError('Canonical projectile surface vector or its routes changed')
    expected = original
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared projectile surface vector changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
        f'    halo2::native_tu15_projectile_surface_vector::project<{str(literal).lower()}>(s,\n'
        '        [](auto &active, std::uint32_t site) { dispatch(active, 0x355d0u, site, false); });\n}')
    include = '#include "physics/runtime/native_tu15_projectile_surface_vector.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner='source_run_physics_live_support_tu15', original_body_sha256=pin,
                    observation_sites=62, literal_callbacks=literal, reference_body_retained=False,
                    caller_sites=callers, child_sites={'184c9e':'355d0','184cb6':'355d0'}),
    }


def install_contact_effects(canonical, prepared, *, literal):
    from specialize_native_operands import group_literal_stack_pops

    entry = 'fbe40'
    pin = '0c8279270009867287a47748a0acdef8865f81e44c4c7e9a335a92285004008c'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    routes = ('case 0xfbe40u:run_fbe40(s);break;', 'case 0xfbe40u:run_fbe40(s);return;',
              's.push(0xfb06eu,0xfb073u);run_fbe40(s);')
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 112 or
            any(text.count('run_fbe40(s);') != len(routes) or
                any(text.count(route) != 1 for route in routes) for text in (canonical, prepared))):
        raise ValueError('Canonical projectile contact effects or their routes changed')
    expected = original
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
        expected, _ = group_literal_stack_pops(expected)
    if current != expected:
        raise ValueError(f'Prepared projectile contact effects changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
        f'    halo2::native_tu15_projectile_contact_effects::publish<{str(literal).lower()}>(s,\n'
        '        [](auto &active, std::uint32_t target, std::uint32_t site) {\n'
        '            if (target == 0x122b60u) { run_122b60(active); return; }\n'
        '            if (target == 0x18af70u) { run_18af70(active); return; }\n'
        '            if (target == 0x18c3e0u) { run_18c3e0(active); return; }\n'
        '            dispatch(active, target, site, false);\n'
        '        });\n}')
    include = '#include "physics/runtime/native_tu15_projectile_contact_effects.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner='source_run_physics_live_support_tu15', original_body_sha256=pin,
                    observation_sites=112, literal_callbacks=literal, reference_body_retained=False,
                    caller_sites={'fb06e':'fb073'},
                    child_sites={'fbe94':'122b60','fbf37':'18af70','fbf6a':'18bbc0','fbfa9':'18c3e0'}),
    }


def install_local_point(canonical, prepared, *, literal):
    entry = '145200'
    pin = '0ec86f59d3e25148ad8c1b849dc277f004d18448c98ca79ec04841b737216da4'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    callers = {'fb326':'fb32b', '14d537':'14d53c', '14d54f':'14d554', '14d865':'14d86a',
               '16bc50':'16bc55', '18171c':'181721', '18198e':'181993'}
    routes = ('case 0x145200u:run_145200(s);break;', 'case 0x145200u:run_145200(s);return;')
    direct = [f's.push(0x{site}u,0x{resume}u);run_145200(s);' for site, resume in callers.items()]
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 61 or
            canonical.count('run_145200(s);') != len(routes) + len(direct) or
            any(canonical.count(route) != 1 for route in (*routes, *direct)) or
            any(prepared.count(route) != 1 for route in (*routes, direct[0]))):
        raise ValueError('Canonical projectile local point or its routes changed')
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    if current != expected:
        raise ValueError(f'Prepared projectile local point changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_tu15_projectile_local_point::transform<{str(literal).lower()}>(s);\n}}')
    include = '#include "physics/runtime/native_tu15_projectile_local_point.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner='source_run_physics_live_support_tu15', original_body_sha256=pin,
                    observation_sites=61, literal_callbacks=literal, reference_body_retained=False,
                    caller_sites=callers),
    }


def install(canonical, prepared, *, literal):
    prepared, spin = install_spin(canonical, prepared, literal=literal)
    prepared, vector = install_surface_vector(canonical, prepared, literal=literal)
    prepared, effects = install_contact_effects(canonical, prepared, literal=literal)
    prepared, point = install_local_point(canonical, prepared, literal=literal)
    return prepared, {**spin, **vector, **effects, **point}
