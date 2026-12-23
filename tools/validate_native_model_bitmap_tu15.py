#!/usr/bin/env python3
"""Compare the model bitmap frames with authenticated TU1.5 code."""

import re

import native_model_bitmap_instructions as binding
from native_tu15_update_validation import validate, memory_arithmetic

UNITS = {'src/rendering/models/source_model_render_tu15_generated.cpp': 'model',
         'src/gameplay/units/source_combat_action_tu15_generated.cpp': 'cache'}
CODE = {
    'd5610': [(0xd5610, 236, 'f67cc5083ccf7074e130d7db4f657776d9fd6be7edaff07b5b8a1bee423e0a57')],
    '138fc0': [(0x138fc0, 181, '33af464731c2c9f2d4af306550d89d55f133ba8a6a5846424e538c05d985d9b9')],
    'd5700': [(0xd5700, 475, '9c5d9eba3df56ee8a355d505d5a2f85334d01fda66a7f93f8a2b2f164de75161')],
    '140510': [(0x140510, 57, '1c1ca6c0d0863e6bbd0320abc67fdfe86d7bc1b7c0444c6b2b9b3cf55672cf5c')],
    'd54d0': [(0xd54d0, 308, 'd1775600694a5f491ecb194dce7643a22d4a4e2113969478a9489a2a1706ecda')],
    'd3b20': [(0xd3b20, 73, '5eedbd5f8dc6618db9f1ad1edfe8c19aba1cf988c2fe359362c093c89d26c60e')],
    'd3b70': [(0xd3b70, 80, '4394dc2b950abd0179388ce7df3997818688a636cf0e277b0d0191e6286e8f39')],
    'd3bc0': [(0xd3bc0, 80, 'fc17adb5bceba2e1b4bb5d0edf0ae17bacc4fd61afa9482dab9f2fee338e2cef')],
    '1404d0': [(0x1404d0, 37, '313c92ceb8b5152e8844673ac25f5dbb415a32ecebb3cee0bb1ca346e2632e33')],
    '138510': [(0x138510, 183, 'c68a3d86bedc5bd37e58c1bb8e43419d6eb0c504d46a992da09c77b48096d4c7')],
    '138780': [(0x138780, 1083, '46d73a3cd400afbdf11c2ff350392f22be57271c0300e7664d1b5b19d1d8b256')],
    '22a880': [(0x22a880, 87, '5627fa380b1aa7ab8450a07ba81cff9a1a82692b1c707a6717ff68909b65bd69')],
    '22a8e0': [(0x22a8e0, 362, '5b0730833f61796504b3b363812ca8831ea9d1b9e32443e79c0a91ef4a532122')],
    '22aa50': [(0x22aa50, 53, '5543226227486e209b8e07b2a34e23c2801c24633136b978cd6ad0197b36d9f5')],
    '22aa90': [(0x22aa90, 439, '08bfa0a3ad414a50a32f5a8660b39e11e6de667244240146a95e530427a019b0')],
    '138c20': [(0x138c20, 368, 'f314b4a618a9861fce3bcdf042791d94869a258df272566d1ffceb3cf6a515a8')],
    '407aa0': [(0x407aa0, 339, '312cf361a0d6d6687b1bb3cf6a80e262c48df4bab5c8ecd80ef8c76749162701')],
    '407ca0': [(0x407ca0, 564, 'aea29727b6a008c7c3cdf588055cf67a7fb7458b0c0e52028450da9bbd80d2f4')],
    '405770': [(0x405770, 120, 'ded328da726d9386547531c322dce85eadf3748cb764ea1445d7328ab8e225a5')],
    '1d490': [(0x1d490, 147, '9d4f0ee7f4ba706c466c61c1a435513dd4b9689d361fc82981559c4586115382')],
    '138f70': [(0x138f70, 77, 'dcb431ec41e0711bfe565954ba2c1881d1579ecb12f98c6c7f374e251b4ac963')],
    '1d2d0': [(0x1d2d0, 243, '3b0a97e78b2c0abe8569fb87984df7718f6ea84623d4e161fd0a0779b2ace70c')],
    'd5130': [(0xd5130, 462, '18419a3dcf8a2a130ac1dd0b6bffa1d33434cfe944c2e3e205ee956f480d438a')],
    'd5300': [(0xd5300, 454, 'f3d59abde330cfdd19384b2801a35216e6b19f755be8f3ed12508bf16c3891b2')],
    'd4f90': [(0xd4f90, 337, 'ec1504e4bfafc093f3bcca43ce5d2eb53a64923474849dbb68d68f47c50a0e08')],
    'd3d90': [(0xd3d90, 469, '45596c38c7c7bb56cbcb85977b7e03cad994354b272b43ef19ac4a0f12e2aedb')],
}


def prepare(entry, source, image, sites):
    if entry in ('d5130', 'd5300'):
        source, count = re.subn(r'(_mm_mul_ss\([^;\n]+)selected\((0x46a160u),s\.image\)',
                                r'\1\2', source)
        assert count == 1
        return memory_arithmetic(source, image, sites, 1)
    if entry == '138780':
        # Each of the three half-float lanes scales by the same memory operand.
        source, count = re.subn(r'(_mm_mul_ss\([^;\n]+)selected\((0x4500b8u),s\.image\)',
                                r'\1\2', source)
        assert count == 3
        return memory_arithmetic(source, image, sites, 3)
    if entry != 'd5700':
        return source
    # These three MULSS displacements are unchanged in the TU1.5 map.
    # Verify their actual instruction bytes before using the host oracle.
    source, count = re.subn(r'(_mm_mul_ss\([^;\n]+)selected\((0x(?:46a258|46a248|1c)u),s\.image\)',
                            r'\1\2', source)
    assert count == 3
    return memory_arithmetic(source, image, sites, 3)


if __name__ == '__main__':
    validate(__doc__, __file__, 'tests/native_tu15_model_bitmap_tests.cpp',
             binding, UNITS, CODE, 2321,
             ('rendering/models/native_tu15_model_bitmap.hpp', 'store(0xd568a,gp[edi]+4,4,0)',
              'store(0xd568a,gp[edi]+4,4,1)'),
             operations={'d5700': 36, '138780': 7, 'd5130': 33, 'd5300': 33, 'd4f90': 3}, prepare=prepare,
             constants=[(0x1404f8, 'e9041400e9041400e9041400dd041400dd041400'),
                        (0x45f290, '0800080008001000000000001000000010001000200020000000000004000800'
                                   '08000800080080006000300010001000'),
                        (0x138bbc, '838813008e881300a7881300c0881300b58b1300b58b130096871300b58b1300'
                                   'da8713002f8813007c8813007c881300b58b1300b58b1300b58b1300b58b1300'
                                   'b58b1300df881300ee881300f6881300e2891300a08a13008e8b1300a88b1300'),
                        (0x4500b8, '0000c842'),
                        (0x46a11c, '00000040'), (0x46a160, '80008037'),
                        (0x46a460, '00007ac4'), (0x46a1dc, '00007a44'),
                        (0x46a180, '6f12833a'), (0x44a7cc, '0000000000000000000020c1'),
                        (0x44a7d8, '000020c10000000000000000000020410000000000000000'
                                   '00000000000020c1000000000000000000002041000000000000000000000000000020c2'),
                        (0x1d524, 'a9d40100acd40100'),
                        (0x1d52c, '0000000001010000010101000000000000010101010101010101010101010101010101010100010001010101010000000000'),
                        (0x1d560, 'ccd40100d3d40100e8d40100efd40100e1d40100fdd40100f6d4010019d5010004d501000bd5010012d50100c5d40100dad4010022d50100'),
                        (0x1d598, '0001020d030405060d0d0d07080d090a0d0d0d0d0d0d0d0d0d0b0c'),
                        (0x40db30, '090911911191a1a100000009040008081292a28a000012920009110a9212a20a12000000121200111111616151516262525211210012001211112121211212222222'),
                        (0x46a0d0, '0000803f'), (0x46a25c, '00008035'),
                        (0x46a24c, '0210003a'), (0x46a258, '00000035'), (0x46a248, '0820803a')],
             headers=['src/physics/runtime/native_tu15_register_block.hpp',
                      'src/physics/runtime/native_tu15_matrix_leaves.hpp',
                      'src/rendering/models/native_tu15_texel_block.hpp',
                      'src/rendering/models/native_tu15_texel_expand.hpp',
                      'src/rendering/models/native_tu15_texel_fetch.hpp',
                      'tests/native_tu15_texel_block_cases.inc',
                      'tests/native_tu15_texel_expand_cases.inc',
                      'tests/native_tu15_texel_fetch_cases.inc',
                      'src/rendering/models/native_tu15_texture_address.hpp',
                      'src/rendering/models/native_tu15_texture_dimensions.hpp',
                      'src/rendering/models/native_tu15_texture_format.hpp',
                      'src/rendering/models/native_tu15_texture_view.hpp',
                      'tests/native_tu15_texture_address_cases.inc',
                      'tests/native_tu15_texture_dimensions_cases.inc',
                      'tests/native_tu15_texture_format_cases.inc',
                      'tests/native_tu15_texture_view_cases.inc',
                      'src/rendering/models/native_tu15_lightmap_interpolation.hpp',
                      'src/rendering/models/native_tu15_lightmap_uv.hpp',
                      'src/rendering/models/native_tu15_lightmap_sample.hpp',
                      'src/rendering/models/native_tu15_model_light_query.hpp',
                      'tests/native_tu15_lightmap_interpolation_cases.inc',
                      'tests/native_tu15_lightmap_uv_cases.inc',
                      'tests/native_tu15_lightmap_sample_cases.inc',
                      'tests/native_tu15_model_light_query_cases.inc',
                      'src/rendering/models/native_tu15_packed_triangle.hpp',
                      'src/rendering/models/source_model_inline_cpu_bitmap_tu15.hpp',
                      'src/rendering/models/source_model_inline_cpu_bitmap_tu15.cpp',
                      'tests/native_tu15_observed_frame_cases.hpp'])
