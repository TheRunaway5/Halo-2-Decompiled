"""Install native TU1.5 shadow bounds and segment clipping after frame-table binding."""

from native_shadow_frame_table import (CANONICAL, PUBLIC_PIN, SELECTED_PIN, digest,
                                       function, require_selected_identity)

HEADER = 'rendering/shadows/native_tu15_shadow_culling.hpp'
OWNERS = {
    '122130': ('expand_bounds', 'cf93900d4d5233af9d08240093d9f35184ea29e87e59e1506be3161391f3de2b'),
    '1681c0': ('clip_segments', 'd831e7597bbcb07891dedbba168c8b0de27f5dbf70b3c8845e405e5ded4c3303'),
}


def call(entry):
    return f'halo2::native_shadow_culling::Frame<WorldState>{{s}}.{OWNERS[entry][0]}()'


def install(canonical, prepared):
    include = f'#include "{HEADER}"\n'
    if (digest(canonical) != CANONICAL or include in prepared or
            digest(function(prepared, 'source_run_shadow_frame_tu15')) != PUBLIC_PIN):
        raise ValueError('TU1.5 shadow culling source or entry changed')
    # Only arm the fade tail when the actual callback and the complete
    # same-unit _ftol2 and dispatcher are exactly the approved owners.
    live = 'struct LiveState : physics_world_runtime_detail::WorldState {\n'
    if (digest(function(prepared, 'run_4bae0')) != 'efa46cfef451e07500fc3418054fe61d485dd2eba46c701715249699f87c7c9a' or
            digest(function(prepared, 'run_32cc0c')) != 'e8be8da7d21b9c34bd8b6582cda976ddea24dfbc13f896117c451363c70a4ad7' or
            digest(function(prepared, 'dispatch')) != 'f4173cc280c10731be2223ca4125cfab0596610d7a77dd77e1eb6f2af97cfc3b' or
            prepared.count(live) != 1):
        raise ValueError('TU1.5 fade call or converter changed')
    # An isolated copy of run_4bae0 still owns its own memory and callbacks.
    include += '#include "rendering/native_tu15_fade_words.hpp"\n'
    prepared = prepared.replace(live, live + '    using ObjectFadeFrame = halo2::native_model_unit_push::FadeWords;\n')
    for entry, (_, pin) in OWNERS.items():
        original = function(canonical, 'run_' + entry)
        require_selected_identity(canonical, original, (SELECTED_PIN,))
        body = function(prepared, 'run_' + entry)
        declaration = f'static void run_{entry}(WorldState &s) {{\n'
        if digest(body) != pin or not body.startswith(declaration) or prepared.count(body) != 1:
            raise ValueError('TU1.5 shadow culling body changed ' + entry)
        installed = declaration + f'    if ({call(entry)}) return;\n' + body[len(declaration):]
        prepared = prepared.replace(body, installed, 1)
    return include + prepared, {key: item[0] for key, item in OWNERS.items()}
