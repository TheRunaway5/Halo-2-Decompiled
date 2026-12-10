"""Bind the native TU1.5 vehicle setup and its two verified continuations."""

import re

from native_vehicle_wheel_offset_20e414_replacements import OWNER, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_motion_prologue_20e350.hpp"\n'
BRIDGE = 'halo2::native_vehicle_motion_prologue_20e350_detail::bridge'
RAW_PIN = '964292503d1357c88d9fd9245e64ca3c84ac7a0c7d29fc9789788753ad641f09'
PREPARED_PIN = '06dd1371c253dff6eddcb3b6a154d8a99043e14ef8c5ed525c0c2fb8442eb2c4'
FIRST_WHEEL = '209b14'
NO_WHEELS = '20a132'
DATA = {
    '4e78d0': '4ecbd0', '526248': '52be5c', 'bb0c0': 'bc200',
    '209abe': '20e3be', '46fc44': '474d04', '46fc5c': '474d1c',
}


def body_span(text):
    owner = OWNER.search(text)
    span = re.search(r'\n(?P<body>.*?)(?=^L209b14:)', owner[0], re.M | re.S) if owner else None
    if not span:
        raise ValueError('Vehicle 20E350 setup or first wheel label unavailable')
    return owner.start() + span.start('body'), owner.start() + span.end('body')


def prepared(canonical):
    start, end = body_span(canonical)
    raw = canonical[start:end]
    routes = ['case 0x209a50u:return 0x20e350u;', 'case 0x209a50u:run_209a50(s);break;',
              'if(s.flags.zf||(s.flags.sf!=s.flags.of))goto L20a132;']
    routes.extend(f'case 0x{old}u:return 0x{new}u;' for old, new in DATA.items())
    if digest(raw) != RAW_PIN or any(canonical.count(route) != 1 for route in routes):
        raise ValueError('Vehicle 20E350 original setup, child or selected operands changed')
    source, count = re.subn(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}',
                            r's.instruction_literal(\1);', raw)
    for old, new in DATA.items():
        source = source.replace(f'selected(0x{old}u,s.image)',
                                f'(s.image==SourcePhysicsContactImage::MapPack11?0x{old}u:0x{new}u)')
    if count != 52 or digest(source) != PREPARED_PIN:
        raise ValueError('Vehicle 20E350 prepared setup changed')
    return source


def replacement(source):
    sites = re.findall(r'instruction_literal\(0x([0-9a-f]+)u\)', source)
    cases = ['    case 0: break;', f'    case 0x{FIRST_WHEEL}u: goto L_vehicle_setup_complete;',
             f'    case 0x{NO_WHEELS}u: goto L{NO_WHEELS};']
    for pc in sites[1:]:
        label = f'L_vehicle_setup_{pc}'
        cases.append(f'    case 0x{pc}u: goto {label};')
        source = source.replace(f'\ns.instruction_literal(0x{pc}u);', f'\n{label}: s.instruction_literal(0x{pc}u);', 1)
    cases.append('    default: throw std::logic_error("Unknown vehicle motion setup continuation");')
    return (f'    switch ({BRIDGE}(s, [](auto &state, auto target, auto site) {{\n'
            '        dispatch(state, target, site, false);\n'
            '    })) {\n' + '\n'.join(cases) + '\n    }\n' + source + 'L_vehicle_setup_complete:\n')


def install(canonical, output):
    original = prepared(canonical)
    start, end = body_span(output)
    native = replacement(original)
    if output[start:end] == native and output.count(INCLUDE) == 1:
        return output, ['20e350']
    if output[start:end] != original or INCLUDE in output:
        raise ValueError('Vehicle 20E350 setup build input changed')
    return INCLUDE + output[:start] + native + output[end:], ['20e350']
