"""Bind TU1.5 probe tracing, resource lookup and the shared page request."""
from native_world_update_queries_replacements import bind_fixed_tu15

INCLUDE = ('#include "rendering/models/native_tu15_lightmap_probes.hpp"\n'
           '#include "rendering/models/native_tu15_lightmap_resources.hpp"\n'
           '#include "rendering/models/native_tu15_lightmap_owner.hpp"\n')
DIRECT = {
    'c19d0': 'native_tu15_factory_model_queries::model_pair',
    '1f7e00': 'native_probe_surface::collision_context',
    '1f8040': 'native_probe_surface::shape',
}
CALLS = {
    **DIRECT,
    '14da70': ('LightmapProbes', 'trace(dispatch, run_14d410, run_14d790)'),
    '1710f0': ('LightmapResources', 'query(dispatch)'),
    'd42b0': ('LightmapResources', 'choose(dispatch, run_1710f0)'),
    '13a030': ('LightmapResources', 'resource()'),
    '130eb0': ('LightmapOwner', 'resolve(dispatch, run_13fe50, run_16e770)'),
}
PROVIDERS = {
    'src/gameplay/units/source_combat_action_tu15_generated.cpp': (
        '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75', {
            'c19d0': ('404fed45bdbd3fcf902bb3494b239f1b6ee67a819f2076e407393aba8af877b9',
                       'c2c9b895c32bacd9287d7376eb8d2b122b2a92340d339f2bd6857b4a5ebc453a'),
        }),
    'src/physics/physics_live_support_tu15_generated.cpp': (
        '1d97a2827ec4426bdd7077b006ea21a2adf19d9020e35fe91ade4be3f357bdb4', {
            '1f7e00': ('f5f7fde15e89a65d1bf9e3933033b09a2825636685a4e06a07af4fba65d2cb1d',
                        '0a244d9a6e47ba5c9126a1ed86e67aea7d39dca628ee8a0a0801efd388835b6a'),
            '1f8040': ('14cc726321cc54486c34b703608dcf151e9fa1883305f27c90e54dd632a4ba9c',
                        'ef0bcf1dd92ab80860f1684d1d350262a0a5faaff777140210a484187e25c9e5'),
        }),
    'src/rendering/models/source_model_render_tu15_generated.cpp': (
        '57359239fb680e03adea12fc0ce9e509fad6bef6ce05f9c03a9a37e7012d16db', {
            '14da70': ('5c66762d9f89702b89c9f9507e6911c12c6d3584267cb7036a794a43666a65a2',
                        '14a0adbc063ce991476f16218a7351849c546bf8978dd4fd9b64ed1b0d7c52a7'),
            '1710f0': ('d65371f1ad8aa94ec22f73f5095bf6f128d60293dcca67e16d55fa3054f79c62',
                        'a79fdb2e5f92e4564289140bfc3b5f9b3b8e1e48c27f4ecb722d17f41199c139'),
            'd42b0': ('82978e352be3b9ead62bbeef226c0a6094f37be35d2d4c12d0fbd5ed3c4ad3ea',
                       '4b97a56cd137a99e672f45c54bf7cf96672866719700669afa00daed8e588b6a'),
        }),
    'src/rendering/effects/source_lens_draw_tu15_generated.cpp': (
        'c46e4119795ccb58f93b2bf923c7c0e418cd3d270ab6a48eee974724e624dce4', {
            '13a030': ('8a73f3f663f1a5d2f40c440978206d009c7a86428c79f7b7244418731a6c5ad9',
                        '5f7069ae1373585e61d572a3bf00246d0292b7dc9fdb16d2127ec920460fa534'),
        }),
    'src/rendering/shadows/source_shadow_frame_tu15_generated.cpp': (
        'dd420e389ace10e043973198d59268c875bebb8a0e7ed2d2f2d04ea2f4f46981', {
            '130eb0': ('00f95c9709416718e9716721fbec0784a9af6e34d93f15d080f78765ff1404de',
                        'bdf150985c97c017188f7617b5ba71cb7eb62678fbeeead24c6c2b3ba4ed1d61'),
        }),
}


def prefix(state, entry):
    if entry == 'c19d0':
        frame = f'halo2::native_tu15_contact::Frame<{state},0>'
        return f'\n    halo2::{DIRECT[entry]}<{state},{frame}>(s);'
    if entry in DIRECT:
        return f'\n    halo2::{DIRECT[entry]}(s);'
    owner, method = CALLS[entry]
    return f'\n    halo2::native_model_bitmap::{owner}<{state}>{{{{s}}}}.{method};'


GAMEPLAY = 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
_model = PROVIDERS['src/rendering/models/source_model_render_tu15_generated.cpp'][1]
PROVIDERS[GAMEPLAY][1].update({
    '14da70': ('003b892546d11620fb999de5186353cdc9f953bb8dd34898db9f143dd932de7a',
               '9377aabd09ef020734b70bdcf8592db3e19e653fbc5e42e61ccb85edf9c7084f'),
    '1710f0': _model['1710f0'], 'd42b0': _model['d42b0'],
})


def gameplay_prefix(state, entry):
    call = prefix(state, entry)
    if entry != '14da70':
        return call
    return call.replace('trace(dispatch,', 'trace([](WorldState& v, std::uint32_t target, '
                        'std::uint32_t site, bool tail) { if (site == 0x14db7bu) run_c19d0(v); '
                        'else dispatch(v, target, site, tail); },')


def install(canonical, output):
    include = INCLUDE
    invoke = prefix
    if 'void source_run_combat_action_tu15(' in canonical:
        invoke = gameplay_prefix
        include += ('#include "gameplay/objects/native_tu15_factory_model_queries.hpp"\n'
                   '#include "physics/runtime/native_tu15_observed_contact_frame.hpp"\n')
    elif 'void source_run_physics_live_support_tu15(' in canonical:
        include = '#include "physics/runtime/native_tu15_probe_surface_lookup.hpp"\n'
    return bind_fixed_tu15(canonical, output, include, PROVIDERS, invoke)
