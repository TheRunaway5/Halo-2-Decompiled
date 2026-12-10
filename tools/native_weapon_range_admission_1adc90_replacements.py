"""Bind the observable range admission and early returns of CombatAction 1ADC90."""

from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


ENTRY = '1adc90'
INCLUDE = '#include "gameplay/units/native_tu15_weapon_range_admission.hpp"\n'
CANONICAL = '0dbd453fc3c2e438b7ea29ed2139ff6bfd31785fcaedf217a5bea311a4a3009c'
PREPARED = '3f350a7e52591b5827678a8dd214c07a1a803f79f51e9b3135ea92a8996efe2e'
RESOLVER = '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75'
BRIDGE_END = '    // END native frame misc 1adc90\n'
NATIVE_ADMISSION = '''    if (!halo2::native_weapon_ranges_detail::reference_mode()) {
        if (halo2::native_tu15_weapon_range_admission::run(s)) return;
        goto L1add20;
    }
'''


def install(canonical, output):
    name = 'run_' + ENTRY
    original = function(canonical, name)
    prepared = function(output, name)
    if digest(original) != CANONICAL:
        raise ValueError('Canonical CombatAction TU1.5 weapon range owner changed')
    require_selected_identity(canonical, original, {RESOLVER})
    if output.count(INCLUDE) == 1 and prepared.count(NATIVE_ADMISSION) == 1:
        return output, [ENTRY]
    if digest(prepared) != PREPARED or INCLUDE in output or prepared.count(BRIDGE_END) != 1:
        raise ValueError('Prepared CombatAction TU1.5 weapon range owner changed')
    updated = prepared.replace(BRIDGE_END, BRIDGE_END + NATIVE_ADMISSION, 1)
    return INCLUDE + output.replace(prepared, updated, 1), [ENTRY]
