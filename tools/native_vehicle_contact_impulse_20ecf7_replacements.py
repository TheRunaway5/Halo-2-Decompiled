"""Bind TU1.5 vehicle contact impulse preparation and its original call sites."""

import re

from native_vehicle_wheel_offset_20e414_replacements import OWNER, digest


INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_contact_impulse_20ecf7.hpp"\n'
PREFIX = ('if (s.image == SourcePhysicsContactImage::TitleUpdate15) { '
          'halo2::native_vehicle_contact_impulse_20ecf7_detail::bridge(s, dispatch); goto L20a592; } ')
RAW_PIN = '362fa809bd94b289f65ace75fbe4ff23247958fb06c0c65f1230d0dbc295634e'
ENTRY = '20a3f7'
END = '20a592'
ORIGINAL_DELTA = 0x4900
DATA = {
    '1d4a00': '1d92c0', '20a450': '20ed50', '20a58e': '20ee8e', '44c5ec': '4500b4',
    '46502c': '46a0cc', '465030': '46a0d0', '46503c': '46a0dc', '465048': '46a0e8',
    '465088': '46a128', '465410': '46a4b0', '518444': '51df54', '526248': '52be5c',
}
CALLBACK = re.compile(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}')
STAGE = re.compile(r'^.*instruction(?:_literal)?\(0x20a3f7u\)[\s\S]*?(?=^L20a592:)', re.M)


def stage(text):
    owner = OWNER.search(text)
    found = STAGE.search(owner[0]) if owner else None
    if found is None:
        raise ValueError('Vehicle contact impulse interval missing')
    return found, owner.start()


def prepare(canonical):
    original = stage(canonical)[0][0]
    routes = ['case 0x209a50u:return 0x20e350u;', 'case 0x209a50u:run_209a50(s);break;',
              'instruction(0x20a3f1u);} if(s.flags.zf)goto L20a592;']
    routes.extend(f'case 0x{old}u:return 0x{new}u;' for old, new in DATA.items())
    if digest(original) != RAW_PIN or any(canonical.count(route) != 1 for route in routes):
        raise ValueError('Vehicle contact impulse executable correspondence changed')
    prepared = CALLBACK.sub(r's.instruction_literal(\1);', original)
    for old, new in DATA.items():
        prepared = prepared.replace(f'selected(0x{old}u,s.image)',
            f'(s.image==SourcePhysicsContactImage::MapPack11?0x{old}u:0x{new}u)')
    return prepared


def install(canonical, output):
    reference = prepare(canonical)
    found, offset = stage(output)
    if found[0] == PREFIX + reference and output.count(INCLUDE) == 1:
        return output, ['20ecf7']
    if found[0] != reference or INCLUDE in output:
        raise ValueError('Vehicle contact impulse prepared interval changed')
    # Keep the dispatch and first instruction on the same line. The preceding
    # collection adapter uses that line as its exclusive boundary.
    index = offset + found.start()
    return INCLUDE + output[:index] + PREFIX + output[index:], ['20ecf7']
