#!/usr/bin/env python3
"""Compare vehicle remainder setup, reduction and CRT result handling on both images."""

import hashlib
import re

import native_physics_wake_replacements as wake
import native_vehicle_remainder_replacements as binding
from native_tu15_sse_test_oracle import Xbe
from native_tu15_update_validation import ROOT, validate
from specialize_native_operands import CALL, CASE, MAPPING, INSTRUCTION

UNITS = {binding.SOURCE: 'vehicle'}
PACK_PIN = 'aaea4c9c58ac02cf5f9cc97a16d688318c59b652e92301078e2547a2a5ea5377'
PACK = {
    '3799bc': [(0x3799bc, 62, 'cde04861ccce74a91bbce881b70aaf466c3a2f3106bd0bc96fde81a8bb8045b9')],
    '379a86': [(0x379a86, 327, 'fa5e611b334b687d06df9bc2924fe1b090ff33cf2b84748f9a05d6b2290ea486')],
    '37a15a': [(0x37a15a, 10, 'de852d6ab8406e5ee3d4b43492a2c0ce8cb89257af83669fa4c498a142a07281')],
    '37a164': [(0x37a164, 14, 'f9c8a37b15037c9d692c6c9b71e487b7b9cf5843021369d193e5facda147b755')],
}
UPDATE = {
    '37d46c': [(0x37d46c, 62, '8258f4dcb449c40f1902f3995b26e59446f730c1a0436e9b9391fb39142eec4d')],
    '37d536': [(0x37d536, 327, 'cd5744581b9d7b4e50b91506d728101cd3ef0caece01f8c670d83a5b46f29801')],
    '37dc0a': [(0x37dc0a, 10, 'c9a4df6b1d7a385b3190c09a687fb16d57cf6b8ce064ec833cee759761c8fa60')],
    '37dc14': [(0x37dc14, 14, 'f9c8a37b15037c9d692c6c9b71e487b7b9cf5843021369d193e5facda147b755')],
}
CONSTANTS = [
    (0x448634, 'ffffffffffffef7f'), (0x44863c, '0000000000001000'),
    (0x448644, '00000000000098c0'), (0x44864c, '0000000000009840'),
    (0x448654, '000000000000f07f'), (0x44865c, '0000000000000000'),
]


def wrappers(path):
    assert path == binding.SOURCE
    return {entry: binding.wrapper(entry) for entry in binding.PINS}


def fixture(image, arithmetic):
    path = ROOT / 'assets/multiplayer-map-pack/demos/update/Updates/default.xbe.03'
    assert hashlib.sha256(path.read_bytes()).hexdigest() == PACK_PIN
    pack = Xbe(path)
    for entry, blocks in PACK.items():
        (start, size, pin), = blocks
        assert start == int(entry, 16)
        assert hashlib.sha256(pack.read(start, size)).hexdigest() == pin
        assert UPDATE[f'{start+0x3ab0:x}'][0][1] == size
    for address, value in CONSTANTS:
        assert pack.read(address-0x3a80, 8) == image.read(address, 8) == bytes.fromhex(value)

    text = (ROOT / binding.SOURCE).read_text()
    selected = re.search(r'^std::uint32_t selected\([^\n]+', text, re.M)[0]
    pairs = dict(CASE.findall(MAPPING.search(text)['cases']))

    def fold(match):
        word, state = match.groups()
        if word not in pairs:
            return match[0]
        if pairs[word] == word:
            return word + 'u'
        return f'({state}==SourcePhysicsContactImage::MapPack11?{word}u:{pairs[word]}u)'

    output, entries = binding.install(text, text)
    assert entries == list(PACK)
    content = [selected]
    for entry in entries:
        content += [f'static void run_{entry}(MathState &);', f'static void update_{entry}(MathState &);']
    folded = text
    for entry in entries:
        raw = wake.body(text, 'MathState', entry)[0]
        prepared = INSTRUCTION.sub(r's.instruction_literal(\1);', CALL.sub(fold, raw))
        assert hashlib.sha256(prepared.encode()).hexdigest() == binding.PINS[entry][1]
        folded = folded.replace(raw, prepared)
        installed = wake.body(output, 'MathState', entry)[0]
        assert installed == binding.wrapper(entry)
        for key in entries:
            installed = installed.replace('run_' + key, 'update_' + key)
        content.extend((raw, installed))
        invalid = text.replace(raw, raw.replace('&s)', '&s )'))
        assert invalid != text
        assert binding.install(text, invalid) == (invalid, [])
        assert binding.install(invalid, text) == (text, [])
    assert binding.install(text, folded) == (output, entries)
    for needle in (selected, 'run_379a86(MathState &s) {', 'run_3799bc(MathState &s) {'):
        damaged = folded.replace(needle, needle+' ', 1)
        assert binding.install(text, damaged) == (damaged, [])
    return '\n'.join(content)


if __name__ == '__main__':
    validate(__doc__, __file__, 'tests/native_vehicle_remainder_tests.cpp',
             binding, UNITS, UPDATE, 130,
             ('physics/vehicles/native_vehicle_remainder.hpp',
              'store(0x379aae,local(0x8e),4,gp[eax])', 'store(0x379aae,local(0x8e),4,0)'),
             constants=CONSTANTS, custom=fixture, entries=wrappers, state='MathState',
             headers=['src/physics/vehicles/physics_vehicle_motion_math_internal.hpp',
                      'src/physics/vehicles/physics_vehicle_runtime_internal.hpp',
                      'tests/native_tu15_observed_frame_cases.hpp'])
