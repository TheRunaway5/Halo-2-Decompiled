"""Replace authenticated TU1.5 live collision and hull helper bodies."""

from native_world_update_queries_replacements import bind_fixed_tu15

INCLUDE = '#include "physics/runtime/native_tu15_live_hull_updates.hpp"\n'
CALLS = {
    '314710': 'solve(run_313bb0)',
    '314ed0': 'insert_edge(run_3149b0, run_314cb0, dispatch)',
    '3139f0': 'release_storage(dispatch)',
    '306ed0': 'project_hit(dispatch)',
    '31fa20': 'compact()',
    '31fb60': 'update_pairs(run_31fa20, dispatch)',
    '31c7a0': 'move(run_31fb60, dispatch)',
    '2e8b40': 'transform_query(dispatch)',
    '3122f0': 'project_weights()',
    '2e7ff0': 'point_to_segment()',
    '2e7e20': 'closest_lines()',
}
PROVIDERS = {
    'src/physics/physics_live_support_tu15_generated.cpp': (
        '1d97a2827ec4426bdd7077b006ea21a2adf19d9020e35fe91ade4be3f357bdb4',
        {
            '314710': ('0d8b7578de1f94bc8e3d8b9c905307c6c5cda881de39844aad279565952e08f2',
                        'f844a1cf83581be0fc8446a6ad88e5ed9669191cf4aadae44c8b67d14ab35a64'),
            '314ed0': ('d231619017a5ca841fc1db48b2b04b4caecb30f28bca868111fe751a6701abe3',
                        'f3821e2f11e98d1d7ccc76fc23e38faca7d2294a3cc4df2d85c616234e27bc12'),
            '3139f0': ('c206d983eb1e95187a2b77908ecdc822fed57da3341ad38bbe8462f39846a15c',
                        '0382f3ca6e857044784a3205f5de3dbb854fa230648d8aa357152a437f80526a'),
            '306ed0': ('ef96e5adf06e926c355826c3b90f614267b8683c0422303ced2d848286835777',
                        'a2fb78bc3ee61fb880479290fc45a2395561061d38cc3b8d86629bac9d8e4c24'),
            '31fa20': ('71c9767a7f9991f49282174985b5c22f7429e7164f78ec43063628e109a25fba',
                        '5b64cf704f42e4a9dcab1b57df62abd1d37a7b30c6cba6c047940800474f5f49'),
            '31fb60': ('5bf7d8d31c44d6765fb3f6988189c84867a8d734147d2417b57828ba27e06007',
                        '03902c8ff1346c245df545c66524a5f88e536221bd0304c504c51661b60bfd4d'),
            '31c7a0': ('5dea34b07eaacfcaaf3b89000d20afaea90e5309fc8d2bdee96f09dfbb82b9cc',
                        '7aa6497c28ba83c1a0694075730dabe459ce510ff7e60a8275a3a025e9b230bb'),
            '2e8b40': ('cd95d451a692285185081e3ae4d6c9b7f45b0512ed24969c2bd7b65546323fce',
                        '289e46ac1e865360a967463e142b2c5e7166e7d729ad4989ff84c33fb72f6032'),
            '3122f0': ('2f73873ee31d27fdd0bc1d8665c8e618c43930173e5cd6b90ee62382138228a7',
                        'e878047f2f6217f7a03914be7356eed3bc2f925d50c2755449bcff5bb3a108f9'),
            '2e7ff0': ('c07d3439d8a87fd637b9174fdf494fcb5d1571e166d392bc7f57687863908e9f',
                        '23dff8d21968b84a59da6f16c787f8c9728b9fb65fb10f1a74ee696916a5c0af'),
            '2e7e20': ('4c0849b9ea0fa2672d77039571ac8548223012115b21dfd2221c37b30074bc2e',
                        'e24aa336aab67519ff8ccd6bdf8ee7996ac88a40e62da060c08706fad14dc7a4'),
        }),
}


def prefix(state, entry):
    return f'\n    halo2::native_live_hull::Update<{state}>{{{{s}}}}.{CALLS[entry]};'


def install(canonical, output):
    return bind_fixed_tu15(canonical, output, INCLUDE, PROVIDERS, prefix)
