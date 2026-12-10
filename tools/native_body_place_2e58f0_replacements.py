"""Bind the TU1.5 SceneDevice packed body placement in its prepared owner."""

from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


ENTRY = '2e58f0'
OWNER = 'run_' + ENTRY
SCENE = 'void source_run_scene_device_constructor_tu15('
INCLUDE = '#include "rendering/renderer/native_tu15_body_place_2e58f0.hpp"\n'
CANONICAL_PIN = '7f447e2326c979a67b178787c7c3f109a36a7a48968d6d8320a0bcb8f8fc2ada'
PREPARED_PIN = 'f4b37c606964f785aa31ccfcb4a4dbdefef76059e89ece6177325eb77cf31aa8'
SELECTED_PIN = '618bc56800beb42be63e189783dd7cf9a98d7b904e56fa92de6523bf86490d7a'
PUBLIC_ENTRY = 'case 0x2e58f0u:run_2e58f0(s);break;'
CANONICAL_CALL = 's.push(0x1d92a9u,selected(0x1d92aeu,s.image));run_2e58f0(s);'
PREPARED_CALL = 's.push(0x1d92a9u,0x1d92aeu);run_2e58f0(s);'
PACKED = {
    '_mm_add_ps(': ('halo2::native_tu15_leaves::ordered_add_ps(', 1),
    '_mm_mul_ps(': ('halo2::native_tu15_leaves::ordered_mul_ps(', 2),
}
HOOK = """    if (halo2::native_body_place_2e58f0::run(s, [](auto &state, std::uint32_t target, std::uint32_t site) {
        switch (site) {
        case 0x2e594bu: case 0x2e5a24u: run_315c90(state); return;
        case 0x2e595eu: case 0x2e5a37u: run_315cb0(state); return;
        case 0x2e597cu: run_2e56a0(state); return;
        case 0x2e5985u: run_1e1010(state); return;
        case 0x2e59f3u: run_2e5760(state); return;
        default: dispatch(state, target, site, false); return;
        }
    }, [](auto value, auto &status) { return native_single_spill(value, status); })) return;
"""


def pin_packed_operands(body):
    # Both paths must keep the original SSE destination as the first operand.
    # This matters when both inputs carry distinct NaN payloads.
    for plain, (ordered, count) in PACKED.items():
        if body.count(plain) != count:
            raise ValueError('SceneDevice 2E58F0 packed operand changed')
        body = body.replace(plain, ordered)
    return body


def install(canonical, emitted):
    if SCENE not in canonical:
        return emitted, []
    original = function(canonical, OWNER)
    owner = function(emitted, OWNER)
    if (digest(original) != CANONICAL_PIN or canonical.count(PUBLIC_ENTRY) != 1 or
            emitted.count(PUBLIC_ENTRY) != 1 or
            function(canonical, 'run_1d9190').count(CANONICAL_CALL) != 1 or
            function(emitted, 'run_1d9190').count(PREPARED_CALL) != 1):
        raise ValueError('SceneDevice 2E58F0 body or caller changed')
    require_selected_identity(canonical, original, (SELECTED_PIN,))
    start = owner.index('{\n') + 2
    if owner[start:].startswith(HOOK) and emitted.count(INCLUDE) == 1:
        retained = owner[:start] + owner[start + len(HOOK):]
        for plain, (ordered, count) in PACKED.items():
            if retained.count(ordered) != count:
                raise ValueError('Installed SceneDevice 2E58F0 operand changed')
            retained = retained.replace(ordered, plain)
        if digest(retained) == PREPARED_PIN:
            return emitted, [ENTRY]
    if digest(owner) != PREPARED_PIN or INCLUDE in emitted or HOOK in emitted:
        raise ValueError('Prepared SceneDevice 2E58F0 owner changed')
    retained = pin_packed_operands(owner)
    return INCLUDE + emitted.replace(owner, retained[:start] + HOOK + retained[start:], 1), [ENTRY]
