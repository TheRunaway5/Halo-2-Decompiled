"""Bind Sandbox's complete TU1.5 player possession resolver."""

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import digest, function
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


ENTRY = 'cdbb0'
INCLUDE = '#include "gameplay/units/native_tu15_player_possession.hpp"\n'
CANONICAL = '188ebeb636c56be847c46aef655fa17657d41a07b584f07c9cfe60eee4da619c'
PREPARED = '368426e3a7bec5dcc602789acc584bc365f633316f14c1fa59f634322cfd67d4'
NATIVE = ('static void run_cdbb0(WorldState &s) {\n'
          '    halo2::native_tu15_player_possession::resolve(s, [](auto &v) { run_bcdf0(v); });\n'
          + PARTITIONED_NATIVE_OWNER_END)


def install(canonical, output):
    name = 'run_' + ENTRY
    original = function(canonical, name)
    prepared = function(output, name)
    if digest(original) != CANONICAL:
        raise ValueError('Canonical Sandbox TU1.5 player possession resolver changed')
    require_selected_identity(canonical, original, {RESOLVER_PIN})
    if prepared == NATIVE and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if digest(prepared) != PREPARED or INCLUDE in output:
        raise ValueError('Prepared Sandbox TU1.5 player possession resolver changed')
    return INCLUDE + output.replace(prepared, NATIVE, 1), [ENTRY]
