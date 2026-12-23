#!/usr/bin/env python3
"""Compare World remap allocation through the real Phantom instruction table."""

from pathlib import Path
import re
import sys

import native_frame_world_heap as heap
from validate_native_frame_world_factory import ROOT, UNIT, build_fixture, digest, validate

TEST = ROOT / 'tests/native_tu15_frame_world_heap_tests.cpp'
PHANTOM = ROOT / 'src/physics/physics_phantom_world_tu15_generated.cpp'
LOGIC = Path('physics/runtime/native_tu15_frame_world_heap.hpp')
INCLUDE = heap.INCLUDE
OWNERS = {**heap.OWNERS, '317bf0': heap.factory.OWNERS['317bf0']}
TAIL = {}
body = heap.body
links = heap.links
CODE = {
    '148a10': (0x149df2, '90566d04ef0d28d110785c35862e7b4b1b748982ec367c7484383f3160ae5208'),
    '22e950': (0x233412, 'f03f50c74c75f8c8ba0c40c021cfd08fbb41c4f913da2326385a9fb40c594499'),
    '317bf0': (0x31b848, '935e80151c5d37cbf69ee1e7343b45c2fc58d32d75cb582592ecab47ade841ac'),
}


def bridge(name, source):
    return heap.factory.bridge(name, source) if name == '317bf0' else heap.bridge(name, source)


def fixture(image, sites):
    unit = UNIT.read_text()
    raw = PHANTOM.read_text()
    assert digest(raw.encode()) == '4fc530babcd5f2c3f870701d0b344665a9b7d7302b7388ee87ab406b717fa679'
    rows = re.search(r'constexpr std::array<Binding,34769> world_sites=\{\{([\s\S]+?)\n\}\};', raw)[1]
    bindings = [(int(key, 16), int(value, 16)) for key, value in re.findall(r'\{0x(\w+)u,0x(\w+)u\}', rows)]
    assert len(bindings) == len(dict(bindings)) == 34769 and bindings == sorted(bindings)
    real = set(bindings)
    for owner in OWNERS:
        pcs = set((int(k, 16), int(v, 16)) for k, v in re.findall(
            r'world_observation_pc\(0x(\w+)u,0x(\w+)u,s\)', body(unit, owner)))
        assert pcs.issubset(real) and len(pcs) == OWNERS[owner].sites
    assert image.read(0x149def, 3).hex() == 'ff6010'
    assert image.read(0x282a9b, 5).hex() == 'e8908c0900'
    output = build_fixture(image, sites, sys.modules[__name__], CODE, {})
    return 'constexpr PhysicsInstructionRemapTu15::Binding remap[]{' + rows + '};\n' + output


if __name__ == '__main__':
    validate(provider=sys.modules[__name__], test=TEST, build=fixture, entries=CODE, scope='heap',
             gate='HALO2_REFERENCE_FRAME_WORLD_FACTORY',
             extra=(PHANTOM, Path(heap.__file__), ROOT / 'src' / LOGIC,
                    ROOT / 'src/physics/runtime/physics_instruction_remap_tu15.hpp',
                    ROOT / 'src/physics/runtime/native_tu15_pool_allocator_abi.hpp',
                    ROOT / 'src/physics/runtime/native_tu15_array_allocator_abi.hpp'),
             support=(ROOT / 'src/physics/native_tu15_array_allocator.cpp',),
             controls=((LOGIC, '0x23328f, slot + 0x2e8', '0x23328f, slot + 0x2ec', 'stores'),
                       (LOGIC, '0x233251, stack + 8', '0x233252, stack + 8', 'access order')))
