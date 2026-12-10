"""Bind the authenticated TU1.5 trigger barrel-request admission owner."""

from native_model_marker_lookup_replacements import digest, function
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


ENTRY = '107610'
OWNER = 'run_' + ENTRY
INCLUDE = '#include "gameplay/weapons/native_tu15_trigger_barrel_admission_107610.hpp"\n'
CANONICAL = 'a11ba00e3a594cc4d62731e5acc77876396b8839753633f55330d70f188b4873'
PREPARED = 'a5127351eada9352ea2476ee3ef649a7e020e3b7246b1304828e2233a0bd168a'
NATIVE = ('static void run_107610(WorldState &s) {\n'
          '    halo2::native_trigger_barrel_admission_tu15::Admission{s,\n'
          '        [](auto &v, std::uint32_t target, std::uint32_t site) { dispatch(v,target,site,false); }\n'
          '    }.run();\n}')


def install(canonical, output):
    original = function(canonical, OWNER)
    require_selected_identity(canonical, original, {RESOLVER_PIN})
    if digest(original) != CANONICAL:
        raise ValueError('Canonical TU1.5 trigger barrel request changed')
    prepared = function(output, OWNER)
    if output.count(INCLUDE) == 1 and prepared == NATIVE:
        return output, [ENTRY]
    if INCLUDE in output or digest(prepared) != PREPARED:
        raise ValueError('Prepared TU1.5 trigger barrel request changed')
    return INCLUDE + output.replace(prepared, NATIVE, 1), [ENTRY]
