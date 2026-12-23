"""Bind TU1.5 particle propagation and complete 17CE40 effect links."""

from native_world_update_queries_replacements import bind_fixed_tu15

INCLUDE = '#include "rendering/effects/native_tu15_effect_vectors.hpp"\n'
CALLS = {
    '178020': 'propagate(run_178020)',
    '17ce40': 'update(run_17dce0, run_17dd50, run_148e20, run_b98b0, native_single_spill)',
}
PROVIDERS = {
    'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp': (
        'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61', {
            '178020': ('7f80968576d44e5893194a4f82f10ca30e1de95d301b7966eda2341b0be006d6',
                        'a7aaf18dfd354fdfec1d0dca602286ce2e3e9130d69f2f25df7d34f8989e1618'),
            '17ce40': ('7dea5cd921666577fcc5a69d44d7dbc9b13837125594bc984415fbcd47a6ee83',
                        '4a5d88f38d4eed40799c97c066728f3dd1d2abdd45ed89ea2a67240d7bfe1b6f'),
        }),
}


def prefix(state, entry):
    return f'\n    halo2::native_effect_vectors::Effect<{state}>{{{{s}}}}.{CALLS[entry]};'


def install(canonical, output):
    return bind_fixed_tu15(canonical, output, INCLUDE, PROVIDERS, prefix)
