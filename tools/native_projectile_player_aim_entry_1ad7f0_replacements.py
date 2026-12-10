"""Bind the player-aim entry and early exits of Sandbox 1AD7F0."""

from native_model_marker_lookup_replacements import digest, function
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


ENTRY = '1ad7f0'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_player_aim_entry.hpp"\n'
CANONICAL = '549df4ca9100b420c7b111c7a655d5b5c13ddec9a35685b4294bb01d8536a26a'
PREPARED = '80437de05320fbd1baedb5553e6e160e2d57e6b26a634655fbdf80326c1d88fd'
BEGIN = 'static void run_1ad7f0(WorldState &s) {\n'
CANDIDATE_RESULT = 's.instruction_literal(0x1ad91bu);'
FAILURE = 'L1adc76:'
END = 'throw std::runtime_error("Original solver fell outside authenticated CFG");'
NATIVE_ENTRY = '''    if (halo2::native_tu15_projectile_player_aim_entry::run(s,
        [](auto &v, std::uint32_t target, std::uint32_t site) {
            switch (target) {
            case 0xcdbb0u: run_cdbb0(v); return;
            case 0x30bd0u: run_30bd0(v); return;
            case 0x1af670u: run_1af670(v); return;
            default: dispatch(v,target,site,false); return;
            }
        })) return;
'''
NATIVE_FAILURE = '''L1adc76:
    halo2::native_tu15_projectile_player_aim_entry::reject(s);
    return;
'''


def install(canonical, output):
    original = function(canonical, 'run_' + ENTRY)
    prepared = function(output, 'run_' + ENTRY)
    if digest(original) != CANONICAL:
        raise ValueError('Canonical Sandbox TU1.5 player-aim owner changed')
    require_selected_identity(canonical, original, {RESOLVER_PIN})
    if output.count(INCLUDE) == 1 and prepared.startswith(BEGIN + NATIVE_ENTRY) and NATIVE_FAILURE in prepared:
        return output, [ENTRY]
    if digest(prepared) != PREPARED or INCLUDE in output:
        raise ValueError('Prepared Sandbox TU1.5 player-aim owner changed')
    updated = (BEGIN + NATIVE_ENTRY + prepared[prepared.index(CANDIDATE_RESULT):prepared.index(FAILURE)]
               + NATIVE_FAILURE + prepared[prepared.index(END):])
    return INCLUDE + output.replace(prepared, updated, 1), [ENTRY]
