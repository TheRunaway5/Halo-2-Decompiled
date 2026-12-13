"""Bind the source-authenticated LiveSupport contact orientation blend."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body


def install(canonical, prepared, *, literal):
    entry = '134730'
    pin = '0cafbc1c870bcaf07c9072f4a868494e3ae52215377ca1341c60420eef848325'
    original = owner_body(canonical, entry, 'WorldState')
    current = owner_body(prepared, entry, 'WorldState')
    callers = {'c0a0f':'c0a14','c2eea':'c2eef','c2f06':'c2f0b','134886':'13488b','1841ac':'1841b1'}
    routes = ('case 0x134730u:run_134730(s);break;', 'case 0x134730u:run_134730(s);return;')
    direct = [f's.push(0x{site}u,0x{resume}u);run_134730(s);' for site, resume in callers.items()]
    if (digest(original) != pin or len(CALLBACK.findall(original)) != 84 or
            canonical.count('run_134730(s);') != len(routes) + len(direct) or
            any(canonical.count(route) != 1 for route in (*routes, *direct)) or
            any(prepared.count(route) != 1 for route in (*routes, direct[-1]))):
        raise ValueError('Canonical contact orientation blend or its routes changed')
    expected = CALLBACK.sub(r's.instruction_literal(\1);', original) if literal else original
    if current != expected:
        raise ValueError(f'Prepared contact orientation blend changed: {digest(current)}')
    wrapper = (current.split('\n', 1)[0] + '\n'
        f'    halo2::native_bsp_contact_orientation_blend::blend<{str(literal).lower()}>(s,\n'
        '        [](auto &active) { run_1343e0(active); },\n'
        '        [](auto &active) { run_134510(active); });\n}')
    include = '#include "physics/runtime/native_bsp_contact_orientation_blend.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner='source_run_physics_live_support_tu15', original_body_sha256=pin,
                    observation_sites=84, literal_callbacks=literal, reference_body_retained=False,
                    caller_sites=callers, child_sites={'134752':'1343e0','13475d':'1343e0','13480a':'134510'}),
    }
