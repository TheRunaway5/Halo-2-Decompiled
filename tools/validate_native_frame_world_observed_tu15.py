#!/usr/bin/env python3
"""Verify the installed World owners against the original unit and Phantom sites."""

import re
import sys
from pathlib import Path

import native_frame_world_observed as rules
import specialize_native_operands as specialize
from validate_native_frame_world_factory import ROOT, UNIT, build_fixture, digest, validate
from validate_native_frame_world_heap import PHANTOM

INCLUDE = rules.INCLUDE
LOGIC = Path(rules.HEADER)
TEST = ROOT / 'tests/native_tu15_frame_world_observed_tests.cpp'
OWNERS = {name: rules.owner(name) for name in (*rules.OWNERS, *rules.EXISTING)}
TAIL = {}
body = rules.factory.body
links = rules.factory.links
CODE = {
    '1dc1a0': (0x1e100e, '9841939f650fb308fd10243f7bb0b0128933b9c3ee92c0fd845cd35342b27443'),
    '2287a0': (0x22d2dd, 'b28b2cc39bccb6329b5dfe55a2549427133708121fd33e5c035f178030322407'),
    '22c660': (0x231036, 'aec4134d0fa931346d9c23840446dbb951f0f4e2180cdbeacf5bfc8b490aa634'),
    '31b950': (0x31f558, '04e2fda37387861145758e1ce13cac76f97c9c62496250a76f19a4f611dd5cb0'),
    '27da90': (0x28154d, 'ed9c95a82f2c5f3e3aef38b9dfca2bd6e77cfb780adde687c5e83a6bb0b80509'),
    '2e5f50': (0x2e9a4f, 'a197f54b1004b8ee27c72b731094816d054088815258f06f26fe6941a8b2013f'),
    '312320': (0x315e47, 'e92aba51d3348ade492f355a76a1cac536148921185247ab6285c6a6f8945254'),
    '31f6c0': (0x3232a6, '0db26efdeb16a589533118980a19bf7339e7d70b1cfeeb03b13628e728e42167'),
    '31f770': (0x32334d, '262715e122b2a27c3168862310f54434eb6c5a8146869e165aa5dd7f15fc9a53'),
    '322060': (0x325c31, 'b64b381ae1e5478fb2b7ed53da423940c772e0f43051cda03f5c87be49c526c9'),
    '3220d0': (0x325ca1, '10a35ce7a6964110c4abd0e3f3a6f0ec72b0a86d40eea1dd60d0691be8bda22b'),
    '322590': (0x3261b2, '223f9d2974d95eab3b71e7bdb21fabaac5f61f56f99075178a26fa68908e2001'),
}


def bridge(name, source):
    if name in rules.OWNERS:
        return rules.factory.bridge(name, source, rules.OWNERS, {}, 'observed')
    return rules.EXISTING[name][0].bridge(name)


def fixture(image, sites):
    unit = UNIT.read_text()
    installed, receipt = specialize.specialize(unit)
    assert rules.install(unit, installed)[0] == installed
    raw = PHANTOM.read_text()
    assert digest(raw.encode()) == '4fc530babcd5f2c3f870701d0b344665a9b7d7302b7388ee87ab406b717fa679'
    rows = re.search(r'constexpr std::array<Binding,34769> world_sites=\{\{([\s\S]+?)\n\}\};', raw)[1]
    bindings = [(int(key, 16), int(value, 16))
                for key, value in re.findall(r'\{0x(\w+)u,0x(\w+)u\}', rows)]
    assert len(bindings) == len(dict(bindings)) == 34769 and bindings == sorted(bindings)
    real = set(bindings)
    headers = ['constexpr PhysicsInstructionRemapTu15::Binding remap[]{' + rows + '};',
               'struct Owner { Word id, first, last, count; bool added; };',
               'constexpr Owner owners[]{']
    for name, owner in OWNERS.items():
        pcs = {(int(canonical, 16), int(actual, 16))
               for canonical, actual in rules.observation_sites(unit, name)}
        assert len(pcs) == owner.sites and pcs.issubset(real)
        headers.append(f'{{0x{name},0x{owner.entry},0x{owner.last},{owner.sites},{int(name in rules.OWNERS)}}},')
        assert receipt['native_frame_owners'][owner.entry]
    headers.extend(['};', 'struct Constant { Word address, value; };', 'constexpr Constant constants[]{'])
    for pc in (0x46a0d0, 0x46a0dc, 0x46a0ec, 0x46a130, 0x46a104, 0x455dc4, 0x231038):
        headers.append(f'{{0x{pc:x},0x{int.from_bytes(image.read(pc, 4), "little"):x}}},')
    headers.append('};')
    for pc, cleanup in ((0x1d76a5, 4), (0x184d28, 0), (0x17a17b, 4), (0x22e40d, 16),
                        (0x22fe9b, 0), (0x230a4f, 12), (0x16e931, 0)):
        ret = bytes([0xc2, cleanup, 0]) if cleanup else bytes([0xc3])
        assert image.read(pc, len(ret)) == ret
    output = build_fixture(image, sites, sys.modules[__name__], CODE, {'1dc1a0': 44, '22c660': 8})
    old = unit[unit.index('struct ObservedWorldState'):unit.index('// END authenticated physics world')]
    new = installed[installed.index('struct ObservedWorldState'):installed.index('// END authenticated physics world')]
    assert output.count(old) == new.count(rules.lookup(unit, installed)) == 1
    return '\n'.join(headers) + '\n' + output.replace(old, new)


if __name__ == '__main__':
    validate(provider=sys.modules[__name__], test=TEST, build=fixture, entries=CODE, scope='observed',
             extra=(PHANTOM, Path(rules.__file__), Path(rules.contacts.__file__), ROOT / 'src' / LOGIC,
                    ROOT / 'src/physics/runtime/physics_instruction_remap_tu15.hpp',
                    *(ROOT / 'src/physics/runtime' / ('native_tu15_frame_world_' + name + '.hpp')
                      for name in ('queries', 'update', 'contacts'))),
             controls=((LOGIC, 'store(0x1e0f19, a + 68, 1, 1)', 'store(0x1e0f19, a + 68, 9, 1)', 'stores'),
                       (LOGIC, '0x22d0bf, contact + c', '0x22d0be, contact + c', 'access order')))
