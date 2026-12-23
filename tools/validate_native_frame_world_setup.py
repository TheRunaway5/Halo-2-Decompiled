#!/usr/bin/env python3
"""Compare installed World setup owners against authenticated TU1.5 code."""

from pathlib import Path
import native_frame_world_setup as rules
from validate_native_frame_world_factory import ROOT, build_fixture, validate

LOGIC = Path('physics/runtime/native_tu15_frame_world_setup.hpp')
TEST = ROOT / 'tests/native_tu15_frame_world_setup_tests.cpp'
CODE = {
    '209040': (0x20d993, 'f2814ff97a008456c11229f11c46ce6539c3f59dfac11857208c4f4343998e0d'),
    '148800': (0x149be5, 'aa1d91efbd7fe23c791a8df1d3f61cd81864d1768219afdde8d711a1b9ca0c4d'),
    '301400': (0x2f5b35, 'a73c7623c58b34b1fc3722d33c83779318fbbca74beeec311bcfa30fa7e18e3d'),
    '302070': (0x2e9608, '13ac41bffee8722e85524ce52fc5b9a5bbca8b11c8b496f7b5caefd0179e53fd'),
    '321f80': (0x325bbc, '650122f2adda58704346ed493fb6cc0005c1a8777b816b97fc44d152877e64f3'),
    '31bad0': (0x31f716, '15231001458380aa07b0c3ded25ae90358e2d98bb7185b0d34f6354f068607f7'),
    '31f640': (0x32321b, 'be101be859db232dde85b50f3f064214bb2e6f705cb983c5613d47f180183bf7'),
    '31f740': (0x3232d8, '991c438a90d93495efb1ce618f3afe85b2e3c166310db8ec0825f8e08bd3060b'),
    '31f6b0': (0x32322b, '87956db89092b2e0797d42672f056ff7c01c2b2cf6a4716f6975fc6a0abf209e'),
    '2ef640': (0x2f3138, 'ac195e9de930c0176f45edc325a7a6684e1e66c3798267a1a1c6b8bd9543fbb2'),
    '2efac0': (0x2f35e5, '056a4e48f0a583d3d8949df82cb4496653269b7aefd9f22fa6ac0eb6a98d2c9a'),
    '2f2070': (0x3051c8, '24ddcc58c2abc002471b22b11298661d41bc30f32e93d29410ef32b20599987e'),
    '315c00': (0x3197ac, '1bcd5cab1803851764d910b334d817d5f252831cb5d78cd57d65d8beefe34927'),
    '315d50': (0x319962, '976fdb7fab9bf1ef0072cb93745adf321e7f4a03eb68ed8a1ce7e2ffd42db986'),
    '300170': (0x303c6e, '5953749714121cd576fb7611fed9ac3f94928a47e3f59085bdbcc3ca71b2f45b'),
    '311680': (0x315186, '479f7f3051942acc4986a419943e7766242d5c4a1f4d72b3b41ed6907dd26b36'),
    '312010': (0x315b96, '38967c1ae0c852257a891c78be56b6dd6d66ff62d4ea8083640dce0301f2e4f2'),
    '313870': (0x317429, '8a9eb719614f466c79e59f57d42dd78ec01abf75ab70ab84ae0fbc378b0ca3af'),
    '313950': (0x317517, '882864289ed6a0b96f9fa7587a1d996bfea87d8a4ddc69a6529702a2f5f77177'),
    '314020': (0x317c35, 'f05fe2871f51cc23e704bce70a516b39bf4d90177726f17906dcceec85f2aac5'),
    '314180': (0x317d16, '79f013f040618b904f951ffaaa8140ad54522cc303079808ed4af04a63f0a4fc'),
    '318870': (0x31c3c7, 'bc02c3b9bd79cd8a6d05f80a08bac4c3d77c3daba955fcf29a9917c8db10bc42'),
    '3138e0': (0x317499, 'e241ce622c4e9fe3378683eaf11be24be14f6743379592858fb442f935944b11'),
    '3114f0': (0x315020, '46e2df461a524d72d95d45df4ffabc0593141762f3c7f0ae7460438a73765820'),
    '3140f0': (0x317ccd, 'cad4347444e330e12e723b8373ba9b9936e1a7c77ffec8530128716edc2ba065'),
    '2e2530': (0x2e609f, '1fcfdd73d40d1653e11ac84c8ad7f86550b65725e98d3f6cd627b0b449a17f58'),
    '2efb60': (0x2f3666, '108e54bf599d09bce74ef8c1f02bbbdd1235ffd43bf350164212f552eb226611'),
    '3119f0': (0x315567, '16b2260213c0f681398b4e5ad52603448214ce7ba2d7ce5d411ddcfc85439dd6'),
    '3126d0': (0x3161e4, '7e6bda0a031f94dbe8477fe3ce3ba2b7e3d761a050d55625bc7d92212670e60c'),
    '22e4e0': (0x23311d, '2dbe92ca82371497c4bc4f3262feb81880092bd41158a00aff89e0ab7e57803c'),
    '2dd590': (0x2e1051, '0f64324adfc1688ba6ba0306f6528696fc3e2b519b2efba6b65338e6807a52a2'),
    '2285a0': (0x22d09d, 'fb2d18bc21311e3f7b80ee3f9c68d2cf33787ac085830b42d1d379d9aa071604'),
    '22a2a0': (0x22edde, 'ce5b073b339a2a7222a8b7ed644346eee48239d677eaa572d6e72755cbbb9d78'),
    '2298b0': (0x22e20a, '7b704ffd92b5c0eb74bb222ba3d126bfd42303d2af17aa96e10724a42ea81804'),
    '22a4e0': (0x22eebd, '2d904cff37ad12aa6761fb02062fc170619ee9f2cfd098a23398d9b1835d5119'),
    '1218c0': (0x122bdd, 'e263726c998e7972b229ba1c45d1893a1fac962834cc8b4bd890ab1124c3c3f5'),
}
ARITHMETIC = {
    '22a2a0': 42,
    '22a4e0': 10,
    '1218c0': 4,
}


def fixture(image, sites):
    assert image.read(0x46a0d0, 4).hex() == '0000803f'
    assert image.read(0x46a0ec, 4).hex() == '17b7d138'
    assert image.read(0x474d10, 4).hex() == '40ac4400'
    assert image.read(0x46e44c, 4).hex() == 'cdcc4c3d'
    assert image.read(0x46a100, 4).hex() == '0000a040'
    assert image.read(0x2e9605, 3).hex() == 'ff6018'
    for ret in (0x318355, 0x318447):
        assert image.read(ret, 3).hex() == 'c20400'
    assert image.read(0x319339, 3).hex() == 'c20800'
    assert image.read(0x22e40d, 3).hex() == 'c21000'
    assert image.read(0x230a4f, 3).hex() == 'c20c00'
    for ret in (0x32227a, 0x31fe64, 0x282bd3, 0x282c08, 0x22fe9b):
        assert image.read(ret, 1).hex() == 'c3'
    return build_fixture(image, sites, rules, CODE, ARITHMETIC)


if __name__ == '__main__':
    validate(provider=rules, test=TEST, build=fixture, entries=CODE, scope='setup',
             extra=(Path(__file__), *sorted((ROOT / 'src/physics/runtime').glob('native_tu15_frame_world_setup*.hpp'))),
             controls=((LOGIC, '0x233109, pool + 0x2e4', '0x233109, pool + 0x2e0', 'stores'),
                       (LOGIC, '0x2e1040, gp[4] + 4', '0x2e1041, gp[4] + 4', 'access order')))
