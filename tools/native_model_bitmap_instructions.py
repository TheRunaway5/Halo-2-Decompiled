"""Bind model bitmap helpers without redirecting other render or gameplay providers."""
from native_world_update_queries_replacements import bind_fixed_tu15, _frame

INCLUDE = ('#include "rendering/models/native_tu15_model_bitmap.hpp"\n'
           '#include "rendering/models/native_tu15_packed_triangle.hpp"\n'
           '#include "rendering/models/native_tu15_texel_block.hpp"\n'
           '#include "rendering/models/native_tu15_texel_expand.hpp"\n'
           '#include "rendering/models/native_tu15_texel_fetch.hpp"\n'
           '#include "rendering/models/native_tu15_texture_address.hpp"\n'
           '#include "rendering/models/native_tu15_texture_dimensions.hpp"\n'
           '#include "rendering/models/native_tu15_texture_format.hpp"\n'
           '#include "rendering/models/native_tu15_lightmap_interpolation.hpp"\n'
           '#include "rendering/models/native_tu15_lightmap_uv.hpp"\n'
           '#include "rendering/models/native_tu15_lightmap_sample.hpp"\n'
           '#include "rendering/models/native_tu15_model_light_query.hpp"\n'
           '#include "rendering/models/native_tu15_texture_view.hpp"\n')
CALLS = {
    'd5610': 'sample(run_d3bc0, run_1cf90, run_d3b20, run_12360, run_1d2d0, run_138d90, run_1346c0)',
    '138fc0': 'texel_count()',
    'd5700': 'interpolate()',
    '140510': 'section_handle()',
    'd54d0': 'scene_sample(dispatch, run_d3bc0, run_1cf90, run_d3b20, run_12360, run_d3b70, run_1d2d0, run_138d90, run_15cb0, run_1346c0)',
    'd3b20': 'resource<0>(dispatch)',
    'd3b70': 'resource<6>(dispatch)',
    'd3bc0': 'resource<4>(dispatch)',
    '1404d0': 'mode_flag(canonical_branch)',
    '138510': 'offset()',
    '138780': 'texel(canonical_branch, run_134960, run_1349e0, run_138360)',
    '22a880': 'expand_rgb565()',
    '22a8e0': 'decode_color(run_22a880)',
    '22aa50': 'decode_dxt3(run_22a8e0)',
    '22aa90': 'decode_dxt5(run_22a8e0)',
    '138c20': 'fetch(run_22aa90, run_22aa50, run_22a8e0, run_358c0, run_138780)',
    '407aa0': 'describe()',
    '407ca0': 'address()',
    '405770': 'resource_type()',
    '1d490': 'decode(canonical_branch)',
    '138f70': 'mip_chain_bytes(run_138fc0)',
    '1d2d0': 'build(dispatch, run_1d490, run_407ca0, run_138f70)',
    'd5130': 'interpolate()',
    'd5300': 'interpolate()',
    'd4f90': 'sample(run_14da70, run_d4350)',
    'd3d90': 'query(run_d4f90, run_e7bc0, run_d3f70)',
}
PROVIDERS = {
    'src/rendering/models/source_model_render_tu15_generated.cpp': (
        '57359239fb680e03adea12fc0ce9e509fad6bef6ce05f9c03a9a37e7012d16db', {
            'd5610': ('656fd24ee275a44e40a43cd41faafedd5915f74b090fdc38ed3bb009a7e9e8e3',
                       '105ffc462fdbe5b15a7aef64fcc2710cd746ea79197cb8b7c1ff71a3dd659353'),
            '138fc0': ('52cf01dd230e4c5b9e60bbe81d2fc7953ec02e8bdec9834087443f031657bc7e',
                       '7298cd72d472266fa88e1d7fe34d76ba4cd93681c09e97dc813bbe7e340ee89c'),
            'd5700': ('1e27b386635a0b0757006cc465683fc1a245be0be177214701a728596e8f7cbe',
                       '8012e803170bc3b39d9e54df1be5f7bed0af8e5b98f51f312c947829a87957be'),
            '140510': ('9dea5408ce3d61b106873e71a0fbe74a889cad91bf1994baf9c52ef119be9230',
                        '1bcbdf971955f96ca43f3962a19ed883312731f29ec88835c6fd0f29f4bd794c'),
            'd54d0': ('2691d20730f29e32039657e856369c809784a9cc650bb2433a02c572df863843',
                       '85127aa2d9367f8cd11eda601c7fa65646a3e96ce60760425cd227658fb86efa'),
            'd3b20': ('2918192b8fe6e038c585c093f89060a508118a2d89073424795f5f6a90019e5a',
                       '9939c1b2848b5650e92eff0afe456f675230835e7daa4086842c5c16a0f7aa2c'),
            'd3b70': ('3a0905a46dbad0553aa9b31b3d526c7841c68be15ac5eb90dba9082217b9935f',
                       '4da06263591c2b12735426046674d331b73b27cf0d01fd6f16efbe47bbfadf1d'),
            'd3bc0': ('c39c849195b9cde3b26b801db14ac9143093d3c27eab4097130aa4c5e2c9524d',
                       'f5e5b4fdf281d33072c9212b668f73217a6860950674a577a003c91ec3835a76'),
            '1404d0': ('c73d6d577a7161a6862678f186c65d2e960a5a706a0029b4e89c670f9d8d9c64',
                        '47fbfd1f0966ce4bed2e42b3fd13e2e4008406cd5048971435d46e0a8e69d9b3'),
            '138510': ('c5334fbb40f400959b8aeabdb229f98c29fd67cb476e0428099854f348a175c7',
                        '035778be7c7ba00514eb6814aa53c80c5b2ab3348d50f18db8f4bbdbb166003d'),
            '138780': ('e34db18f5671ba5e5112f0e205aa6cf8fe29923e41348c4e97ed04950925131b',
                        '6ea38f847627b4e3e17290800ae257579070a10700aac63e9e3d5141c282cc5a'),
            '22a880': ('760b6966c2ce3613933b251d196a138c8e9f921c949ab0e34e445df2cdfe2034',
                        '300ffe77ea75b0ca9ba0433646063658e9c0381899718e983fb3e0ca775e9278'),
            '22a8e0': ('9bc7e6387e94f5627b71fe6605724ca9ea364ec94d285f66838992176765ff4d',
                        'f9a78e31f6822b9a81abef75f60609bd4a5b5c528135e2815b2af5daf4b4d796'),
            '22aa50': ('516a0dc77a675e247f622c94a78171ba44683b86d83adbdb488546e99103e39b',
                        '96fc61eaaf83bc45a1b7a2495f1ad66df8bbeb2e068bc867458ea314cd4a2d6e'),
            '22aa90': ('c4b543be68ceb3d9357c76eceb24750261e43a6d91c2694e7e91fd604de45203',
                        'd3da4f0ffedbc1a36ba28a9299056d28912ba7d376a899cf6c6198784bdcfece'),
            '138c20': ('bd14ac2c68a37c98681663d38d43f98457095dd0baf77a48fb65d3fd4570fc57',
                        '0ba1abc71aeabaa1591f00f9d423c34dc872b2a05a491c046a1f7cb10b82af89'),
            '407aa0': ('65c82751f0e2c0db741557e06cf1bcee74b49de981a4a6a1ad1f6d83401557d4',
                        '6160ca6987003802b215b725cce7eb0bc46d6f795c6b21ee6c8b46b31156ef1f'),
            '407ca0': ('ddc01cf2639404528e29a45ca438904cb70d967d59b975c5b0b49900ff05ba93',
                        '743d78e0c0fd452cfa0f48c2b7e3e20abb1051dcce0f0e62179fbd9a19571775'),
            '405770': ('284a369a940dd9c1cc5991238196a26a8e66b73d61e0894f9cbb0ab750b3286e',
                        'a246fab4ca68b076de261357933093a5ce877b711f22da0d0e9dd12c67abdca1'),
            '1d490': ('cad274411041c81470ca6413b629c4209b52d5f5303a14e4eeda37a25c5dbaea',
                       '7e479fd6081358fc621e619d9f4f08d7fb5863312a571710167809a3e152671b'),
            '138f70': ('8524d3ae4e8d542f99acfd52cef4614c66791c4830fef6371b39d918944a295a',
                        '06821779c8a1d7655de22a5e160daabb6b4fbbd81b6d05b9cf1819789467ae3f'),
            '1d2d0': ('98508af166c2cde69eae57489c4073e215e78ab2add072052a7523485b54f10c',
                       '5090f13d299e915499e5b8ff4439e613909906920f9dd22642579b5abbf2b4e7'),
            'd5130': ('2c08965ba50416f03ee4949fd413e325789d719d8e8a1c95b05d0757589f70d5',
                       '880cceb5f889eaf1f286a4ebb7ce9be4d0c610966f4407449280a29cd00c88b2'),
            'd5300': ('770ce30e682881b2816b85ce8653068fb7f4920da8ca9319c15ec5b2e2107b15',
                       '2ccd0ad6cd7a6422f899c3a51f33417871e404390d437c500c0a2b31537b0972'),
            'd4f90': ('b4c491ffe305ba2726c9d43793a7b3ce8258235969d61160019cc24b64629398',
                       '92032e2bd0c3d4bd0475c3d07853d8528330ef22b03e3a9de7e9e5cab3f31540'),
            'd3d90': ('21ece618cd26b6c2e457c302c5d0bdee71aed1197d2ec2e06cc3efc750f70167',
                       'a58b791c1650a08626eac7bd85ea814f6ebc04b944a58d975a38ea04a25abb3b'),
        }),
}


# The cache query made at 1D2EA dispatches through the gameplay provider.
# Bind the shared descriptor chain there under its own address selector.
# Every body is checked separately in each source before substitution.
_shared = PROVIDERS['src/rendering/models/source_model_render_tu15_generated.cpp'][1]
GAMEPLAY = 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
PROVIDERS[GAMEPLAY] = (
    '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75',
    {**{entry: _shared[entry] for entry in (
        '138fc0', '407aa0', '407ca0', '405770', '1d490', '138f70', '1d2d0', 'd5700', '140510',
        'd3b20', 'd3b70', 'd3bc0', '1404d0', '138510', '22a880', '22a8e0', '22aa50', '22aa90',
        '138c20', 'd5130', 'd5300', 'd4f90')},
     'd5610': ('6c241f322b41de505aef9ab4af84423637f9770cc8f9a2f63f5b9b8859027d95',
               '697408eca802b0e69b81230f96fe7babb5d4edcbaafd3e2e9c7a25214653e747'),
     'd54d0': ('0ce0e29be59e640ffc8ea951ed63323059f12017df7aee015ee8289abf62a518',
               '1dd80910cbeef90adad90ab42727ba268ed4367b0943f8789498bd37ecb12edc'),
     '138780': ('a3932e1ea3ae8979a4bc435693f1e3227c4a7338c4a91e190da2f737f854eca1',
                '52da7c4f2bde867f0bc0061e1d94b00f92d3bb0edf7d68fe3ea5270b07609456')},
)

TEXEL_OWNERS = {
    '138510': 'Fetch',
    '138780': 'Expand',
    '22a880': 'Block',
    '22a8e0': 'Block',
    '22aa50': 'Block',
    '22aa90': 'Block',
    '138c20': 'Fetch',
    '407aa0': 'Dimensions',
    '407ca0': 'TextureAddress',
    '405770': 'TextureFormat',
    '1d490': 'TextureFormat',
    '138f70': 'TextureFormat',
    '1d2d0': 'TextureView',
    'd5130': 'LightmapInterpolation',
    'd5300': 'LightmapUV',
    'd4f90': 'LightmapSample',
    'd3d90': 'ModelLightQuery',
}


def prefix(state, entry):
    if entry == 'd5700':
        return f'\n    halo2::native_packed_triangle::Triangle<{state}>{{{{s}}}}.{CALLS[entry]};'
    owner = TEXEL_OWNERS.get(entry, 'Bitmap')
    return f'\n    halo2::native_model_bitmap::{owner}<{state}>{{{{s}}}}.{CALLS[entry]};'


def gameplay_prefix(state, entry):
    call = prefix(state, entry)
    if entry == 'd5610':
        call = call.replace('.sample(', '.sample<true>(')
    if entry in ('d5610', 'd54d0'):
        return call.replace('run_1346c0', '{dispatch, 0x1346c0u}')
    if entry == '138780':
        return call.replace('run_1349e0', '{dispatch, 0x1349e0u}')
    return call


def install(canonical, output):
    invoke = gameplay_prefix if 'void source_run_combat_action_tu15(' in canonical else prefix
    return bind_fixed_tu15(canonical, output, INCLUDE, PROVIDERS, invoke)


def separate_bitmap_observer(canonical, output):
    """Only the pinned D45A5 call has a handle, EDI, return store and immediate D5610.

    The D4EBF call, indirect dispatch and any other D5610 still reach the
    adapter's D5610 check with no qualified request and must be rejected.
    No other instruction touches the adapter between D459D and D563E.
    """
    import native_model_lightmap_hits as hits

    original = _frame(canonical, 'd4350')
    caller = _frame(output, 'd4350')
    callee = _frame(output, 'd5610')
    if (not original or original[2] != hits.HIT_DIGESTS[0] or not caller or
            not callee or output[callee[0]:callee[1]] != prefix('WorldState', 'd5610')):
        return output
    state = '    using physics_world_runtime_detail::WorldState::WorldState;'
    start = '    FpScope scope(fp);LiveState s{m,observe,services,image};s.load(abi);'
    if output.count(state) != 1 or output.count(start) != 1:
        return output
    body = output[caller[0]:caller[1]]
    # The native BSP hit already marks these three instruction sites.
    # Keep the same narrow adapter for the pinned generated caller.
    if caller[2] == hits.HIT_DIGESTS[1]:
        for pc in ('d459d', 'd45a1', 'd45a5'):
            old = f's.instruction_literal(0x{pc}u);'
            if body.count(old) != 1:
                return output
            body = body.replace(old, f'halo2::native_model_bitmap::bitmap_instruction(s,0x{pc}u);')
        output = output[:caller[0]] + body + output[caller[1]:]
    elif hits.INCLUDE not in output or body != hits.prefix('WorldState', 'd4350'):
        return output
    # Model animation and copy owners authenticate the complete LiveState.
    # Keep the observer on the private service route for this invocation.
    output = output.replace(start, '''    FpScope scope(fp);
    const auto* binding=private_cpu_bitmap::BitmapInstructions::for_model(m,services,entry);
    LiveState s{m,observe,binding ? binding->routed() : services,image};
    s.load(abi);''')
    return output
