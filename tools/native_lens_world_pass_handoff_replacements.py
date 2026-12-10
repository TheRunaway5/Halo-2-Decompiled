"""Bind Lens Draw's authenticated 13660 world-pass handoff and return."""

from native_lens_draw_device_state_replacements import PUBLIC_PIN, SELECTED_PIN
from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "rendering/effects/native_tu15_lens_world_pass_handoff.hpp"\n'
OWNER = 'run_13660'
LABEL = 'L13756:'
CANONICAL_PIN = '6c3a6ec5947eb1f1912691a71f6a4ec1dccac930e7671281a075e04949c66063'
PREPARED_SUFFIX_PIN = 'bb07ecbf46a7da383086dba43a116b0502d1229bbbd7f61f32b36e864cfd1441'
CALL = '[](auto &state, std::uint32_t target, std::uint32_t site) { dispatch(state,target,site,false); }'


def install(canonical, prepared):
    original = function(canonical, OWNER)
    if digest(original) != CANONICAL_PIN:
        raise ValueError('Canonical lens world-pass parent changed')
    require_selected_identity(canonical, original.split(LABEL, 1)[1], (SELECTED_PIN,))

    owner = function(prepared, OWNER)
    if (owner.count(LABEL) != 1 or prepared.count(owner) != 1 or INCLUDE in prepared
            or digest(function(prepared, 'source_run_lens_draw_tu15')) != PUBLIC_PIN
            or digest(owner[owner.index(LABEL):]) != PREPARED_SUFFIX_PIN):
        raise ValueError('Prepared lens world-pass handoff changed')
    route = f'{LABEL}\n    if (halo2::native_lens_world_pass_handoff::run(s,{CALL})) return;\n'
    return INCLUDE + prepared.replace(owner, owner.replace(LABEL + ' ', route, 1), 1)
