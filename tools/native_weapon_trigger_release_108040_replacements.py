"""Bind the authenticated TU1.5 released-barrel latch owner."""

from hashlib import sha256

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import function
from native_selected_operand_binding import require_selected_identity


ENTRY = '108040'
INCLUDE = '#include "gameplay/weapons/native_tu15_trigger_release_108040.hpp"\n'
CANONICAL = '30a880b1507c264c709260bdf67605baf0b08e6c90ecb3a5d08d4c46643695c6'
PREPARED = '7ae9946730c62850a50a3ecd3e3d6b882ec0553b451634267af8db4f9e186b3f'
RESOLVER = 'cc3118fc8d131fc3d8beb8e314827a9412e84288f99b72509be63ff966688b61'
NATIVE = ('static void run_108040(WorldState &s) {\n'
          '    halo2::native_weapon_trigger_release_tu15::release(s);\n'
          + PARTITIONED_NATIVE_OWNER_END)


def install(canonical, output):
    original = function(canonical, 'run_' + ENTRY)
    prepared = function(output, 'run_' + ENTRY)
    if sha256(original.encode()).hexdigest() != CANONICAL:
        raise ValueError('Canonical TU1.5 released-barrel latch changed')
    require_selected_identity(canonical, original, {RESOLVER})
    if output.count(INCLUDE) == 1 and prepared == NATIVE:
        return output, [ENTRY]
    if INCLUDE in output or sha256(prepared.encode()).hexdigest() != PREPARED:
        raise ValueError('Prepared TU1.5 released-barrel latch changed')
    return INCLUDE + output.replace(prepared, NATIVE, 1), [ENTRY]
