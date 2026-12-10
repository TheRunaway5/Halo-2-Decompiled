"""Install the complete native TU1.5 1071D0 barrel-admission owner."""

from native_model_marker_lookup_replacements import digest, function
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


ENTRY = '1071d0'
OWNER = 'run_' + ENTRY
INCLUDE = '#include "gameplay/weapons/native_tu15_barrel_fire_admission.hpp"\n'
CANONICAL = '8b83f537ff50555a401c419c03aca4d08c1a653df781fd116c9a1453179d3c3b'
PREPARED = '476386064ab5d4c66a49c4b11ff5c358e49a79ba209680960bbd683e4cd2032a'
NATIVE = (f'static void {OWNER}(WorldState &s) {{\n'
          '    halo2::native_tu15_barrel_fire_admission::Admission{s}.run();\n}')


def install(canonical, output):
    original = function(canonical, OWNER)
    require_selected_identity(canonical, original, {RESOLVER_PIN})
    if digest(original) != CANONICAL:
        raise ValueError('Canonical TU1.5 barrel fire admission changed')
    prepared = function(output, OWNER)
    if prepared == NATIVE and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if digest(prepared) != PREPARED or INCLUDE in output:
        raise ValueError('Prepared TU1.5 barrel fire admission changed')
    return INCLUDE + output.replace(prepared, NATIVE, 1), [ENTRY]
