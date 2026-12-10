"""Bind the whole actual TU1.5 1EEB00 effect record writer."""

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


ENTRY = '1eeb00'
OWNER = 'run_' + ENTRY
INCLUDE = '#include "gameplay/units/native_tu15_effect_record_1eeb00.hpp"\n'
ORIGINAL = '1f0d61e1d37d3e63040340f02c652fbf8265075635ed817fb105a461dfeffaf5'
PREPARED = '59356b370d7ba705add7bacddf43acf3f28da5fc9923a315460494e12eb5de89'
RESOLVER = '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75'
NATIVE = ('static void run_1eeb00(WorldState &s) {\n'
          '    halo2::native_tu15_effect_record_1eeb00::publish(s);\n'
          + PARTITIONED_NATIVE_OWNER_END)


def install(canonical, output):
    if 'void source_run_combat_action_tu15(' not in canonical:
        return output, []
    original = function(canonical, OWNER)
    prepared = function(output, OWNER)
    if (digest(original) != ORIGINAL or output.count(prepared) != 1 or
            canonical.count('case 0x1eeb00u:run_1eeb00(s);break;') != 1 or
            output.count('case 0x1eeb00u:run_1eeb00(s);break;') != 1):
        raise ValueError('Canonical TU1.5 1EEB00 record writer or entry changed')
    require_selected_identity(canonical, original, {RESOLVER})
    if prepared == NATIVE and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if digest(prepared) != PREPARED or INCLUDE in output:
        raise ValueError('Prepared TU1.5 1EEB00 record writer changed')
    return INCLUDE + output.replace(prepared, NATIVE, 1), [ENTRY]
