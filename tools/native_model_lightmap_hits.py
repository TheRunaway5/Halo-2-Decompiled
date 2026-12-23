"""Bind the TU1.5 D4350 lightmap surface hit to its model provider."""
from native_world_update_queries_replacements import bind_fixed_tu15

INCLUDE = '#include "rendering/models/native_tu15_lightmap_hit.hpp"\n'
HIT_DIGESTS = ('476742a6cb36b21e4935bccd7f04de4771681efdf24dd76b281eee5d7850689c',
               '8b1112866b4b3f95e6aa031d7657af26b21e514ea127df9270661a6392d81474')
CALLS = {'d4350': 'lightmap_hit'}
GAMEPLAY = 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
PROVIDERS = {
    GAMEPLAY: (
        '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75', {
            'd4350': ('9bfde143fafb67d7d0dfa9e6e41ad5d527975771050d7832a8557dbfe6336837',
                       '14e01db06fa7f55a8c1fbe01d0571395254e49c8fb7aa8615652e43a54282126'),
        }),
    'src/rendering/models/source_model_render_tu15_generated.cpp': (
        '57359239fb680e03adea12fc0ce9e509fad6bef6ce05f9c03a9a37e7012d16db', {
            'd4350': HIT_DIGESTS,
        }),
}


def prefix(state, entry):
    return (f'\n    halo2::native_model_bitmap::{CALLS[entry]}<{state}>(s, '
            '{dispatch, run_d42b0, run_1404d0, run_140510, run_d5130, run_d54d0, '
            'run_d5ae0, run_d5b70, run_d5300, run_d5610, run_d5700, '
            'run_1349e0, run_24470, run_241a0, run_d58e0, run_24570});')


def gameplay_prefix(state, entry):
    return (prefix(state, entry)
            .replace('run_1349e0', '{dispatch, 0x1349e0u}')
            .replace('run_24570', '{dispatch, 0x24570u}, true'))


def install(canonical, output):
    invoke = gameplay_prefix if 'void source_run_combat_action_tu15(' in canonical else prefix
    return bind_fixed_tu15(canonical, output, INCLUDE, PROVIDERS, invoke)
