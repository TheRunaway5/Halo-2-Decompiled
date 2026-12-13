"""Bind the full observed TU1.5 virtual allocation wrapper in its eight owners."""

from hashlib import sha256
import re


PROVIDERS = (
    'startup_sound_storage', 'sandbox_special', 'physics_live_support',
    'final_startup_storage', 'render_object_startup', 'renderer_debug_storage',
    'renderer_transparent_storage', 'ui_script_startup',
)
INCLUDE = '#include "rendering/renderer/native_tu15_virtual_alloc_observed.hpp"\n'
ENTRY = '33b3ac'
REFERENCE_PINS = {
    '1b4458401876936c4add1277c67ec374ca14f505fbad1a6287d6f140e0253b7d',
    'b764001d4aba09f7d63275609693a18197663539ac34d7436c4288f115d09be1',
    'a7fe096c128aa52f2d0ba24f974e527a34fb4d53750876e3f44931cd94464b1f',
}


def install(canonical, output, *, literal):
    from native_frame_misc_replacements import (
        OWNERS, PARTITIONED_NATIVE_OWNER_END, admitted, body, digest, markers, prefix,
    )
    from native_live_support_leaves_replacements import identity_operands

    names = [owner for owner in PROVIDERS if f'void source_run_{owner}_tu15(' in canonical]
    if not names:
        return output, {}
    if len(names) != 1:
        raise ValueError('Expected one TU1.5 virtual allocation wrapper provider')
    owner = names[0]
    public = re.search(rf'^void source_run_{owner}_tu15\(.*?^}}', canonical, re.M | re.S)
    original = body(canonical, ENTRY, complete_cfg=True)
    current = body(output, ENTRY, complete_cfg=True)
    if (not public or 'constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;' not in public[0] or
            public[0].count('case 0x33b3acu:run_33b3ac(s);break;') != 1 or
            not admitted(canonical, ENTRY) or not identity_operands(canonical, original) or not current):
        raise ValueError(f'{owner} virtual allocation wrapper body or route drifted')

    expected = re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1', original[0])
    expected = re.sub(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}',
                      r's.instruction_literal(\1);', expected)
    old_bridge = prefix(ENTRY, original)
    if literal and current[0].count(old_bridge) != 1:
        raise ValueError(f'{owner} virtual allocation wrapper bridge changed')
    current_code = current[0].replace(old_bridge, '', 1) if literal else current[0]
    if current_code != (expected if literal else original[0]):
        raise ValueError(f'{owner} prepared virtual allocation wrapper drifted')

    split = current_code.count('run_2dbc84(s);')
    if split != int(owner == 'physics_live_support'):
        raise ValueError(f'{owner} virtual allocation status child changed')
    call_status = ('run_2dbc84(child);' if split else
                   'dispatch(child, 0x2dbc84u, 0x33b3cfu, false);')
    tag = 'true' if literal else 'false'
    replacement = (
        f'static void run_{ENTRY}(WorldState &s) {{\n'
        f'    halo2::native_virtual_alloc_wrapper_detail::run_observed<{tag}>(s,\n'
        '        [](auto &child, std::uint32_t target, std::uint32_t site) {\n'
        '            dispatch(child, target, site, false);\n'
        '        },\n'
        f'        [](auto &child) {{ {call_status} }});\n'
        + PARTITIONED_NATIVE_OWNER_END)
    output = output[:current.start()] + replacement + output[current.end():]
    begin, end, _, _ = markers(ENTRY)
    if literal:
        reference = re.compile(re.escape(begin) + r'.*?' + re.escape(end), re.S)
        copies = reference.findall(output)
        if len(copies) != 1:
            raise ValueError(f'{owner} virtual allocation wrapper reference missing')
        if sha256(copies[0].encode()).hexdigest() not in REFERENCE_PINS:
            raise ValueError(f'{owner} virtual allocation wrapper reference drifted')
        output = reference.sub('', output, count=1)
        output = output.replace(OWNERS[ENTRY]['include'], '', 1)
    return INCLUDE + output, {ENTRY: dict(owner=owner, image='TitleUpdate15',
        original_body_sha256=digest(original), observation_sites=19, literal_callbacks=literal,
        local_status_child=bool(split))}
