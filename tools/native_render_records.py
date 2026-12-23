"""Install fixed TU1.5 render record and decorator functions."""
from native_world_update_queries_replacements import bind_fixed_tu15

RECORDS = '#include "rendering/native_tu15_render_records.hpp"\n'
DECORATORS = '#include "rendering/world/native_tu15_decorator_producer.hpp"\n'
PROVIDERS = {
    'src/rendering/shadows/source_shadow_frame_tu15_generated.cpp': (
        'dd420e389ace10e043973198d59268c875bebb8a0e7ed2d2f2d04ea2f4f46981', {
            '1e2b0': ('7b2d1b721497e684a1b3c55848cb675e3e90df755293b7e65478c07f4ad8d459',
                       '4bc120190595a850bb441aa6d0ca1537d1daf583a81230d32fbbbe0cd47108bf'),
            '41630': ('eba8d583ddd7283748204319280a5cb534a6370be1567daf1e34a43e15958ed4',
                       'b224e9724da7cf8030de0f7f34d2b24a4508c3de37ec011ea5463a23365bf069'),
        }),
    'src/rendering/effects/source_effect_particle_draw_tu15_generated.cpp': (
        '892cf508106b0c182d59e4dba45804e434a1833003cfb3c322f9a8875c54d7fb', {
            '22ace0': ('72f591576423996eed4d4e881f53f0947db4302c324f659a4277c12eccd3d7f4',
                        '264f75a2c008d38cea46c7b6d44c741367921c1aad7de9c4c2d52e96d9907b8d'),
        }),
}
CALLS = {
    '1e2b0': ('native_render_records::Records', 'allocate()'),
    '41630': ('native_decorator_producer::Producer', 'run(dispatch)'),
    '22ace0': ('native_render_records::Records', 'particle_field()'),
}


def prefix(state, entry):
    owner, method = CALLS[entry]
    return f'\n    halo2::{owner}<{state}>{{{{s}}}}.{method};'


def install(canonical, output):
    include = RECORDS
    if 'void source_run_shadow_frame_tu15(' in canonical:
        include += DECORATORS
    return bind_fixed_tu15(canonical, output, include, PROVIDERS, prefix)
