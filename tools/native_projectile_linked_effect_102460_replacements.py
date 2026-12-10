"""Bind both TU1.5 projectile linked-effect record writers."""

from native_frame_misc_replacements import PARTITIONED_NATIVE_OWNER_END
from native_model_marker_lookup_replacements import digest, function
from native_selected_operand_binding import require_selected_identity


ENTRY = '102460'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_linked_effect.hpp"\n'
CANONICAL = {
    'source_run_physics_live_support_tu15': 'c3d76830d56d57ccdf8b8a901a9991d93b5633c5fc805ca1e737519ae27b1a78',
    'source_run_combat_action_tu15': '69683ec6ba7b970fe58e69686c725d4bd8ff3ea4caf14b2d7b4e5edc61d50fe6',
}
RESOLVER = '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75'
PREPARED = {'ec147039a7c858835b5318a9a9118732e65c2541860d4680f4a313b21318a6cb',
            '96dd5dc9e174f558e8f4e6d4949949fbc6d41aa4aedb5a2956faeed64019674a'}
NATIVE = ('void run_102460(WorldState &s) {\n'
          '    halo2::native_tu15_projectile_linked_effect::publish(s);\n'
          + PARTITIONED_NATIVE_OWNER_END)


def install(canonical, output):
    name = 'run_' + ENTRY
    owners = [owner for owner in CANONICAL if f'void {owner}(' in canonical]
    original = function(canonical, name)
    prepared = function(output, name)
    if len(owners) != 1 or digest(original) != CANONICAL[owners[0]]:
        raise ValueError('Canonical TU1.5 projectile linked-effect writer changed')
    require_selected_identity(canonical, original, {RESOLVER})
    if prepared.removeprefix('static ') == NATIVE and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if digest(prepared) not in PREPARED or INCLUDE in output:
        raise ValueError('Prepared TU1.5 projectile linked-effect writer changed')
    linkage = 'static ' if prepared.startswith('static ') else ''
    return INCLUDE + output.replace(prepared, linkage + NATIVE, 1), [ENTRY]
