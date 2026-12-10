"""Bind the complete call-free original Combat Action E8900 predicate."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK
from native_selected_operand_binding import require_selected_identity


ENTRY = 'e8900'
OPEN = 'static void run_e8900(WorldState &s) {\n'
INCLUDE = '#include "gameplay/units/native_tu15_combat_action_predicate.hpp"\n'
HOOK = '    if (halo2::native_combat_action_predicate::run(s)) return;\n'
CANONICAL = '1b618400cf080ab2b1959b6e65369987b416cdc9e9aa53c80746c99133189ecb'
PREPARED = '8d9277728485636d899d487a33b7e95283ca3ea47ca51ad8d197d6f65fa42446'
RESOLVER = '7b1e3e35e2876b19b074a87b5235526135a7effaaa31c63b2e86450091613d75'
SITES = ('e8900', 'e8903', 'e8907', 'e890a', 'e890c', 'e8911', 'e8919', 'e891b', 'e891d', 'e891f',
         'e8927', 'e892a', 'e892c', 'e8934', 'e893c', 'e8940', 'e8948', 'e8950', 'e8954', 'e8958',
         'e895b', 'e895d', 'e8960', 'e8962', 'e8966', 'e8969', 'e896b', 'e896e', 'e8971', 'e8972',
         'e8975', 'e8977', 'e897f', 'e8983', 'e8985', 'e898a', 'e8992', 'e8995', 'e8997', 'e899a',
         'e899e', 'e899f', 'e89a2', 'e89a4', 'e89a6', 'e89a7', 'e89a9')
CALLERS = (('e81a8', 'e81ad'), ('e81f0', 'e81f5'), ('e81fd', 'e8202'))


def prepare(canonical):
    original = function(canonical, 'run_e8900')
    caller = function(canonical, 'run_e8110')
    if digest(original) != CANONICAL or caller.count('run_e8900(s);') != len(CALLERS):
        raise ValueError('Canonical Combat Action E8900 predicate or callers changed')
    for site, resume in CALLERS:
        line = f's.push(0x{site}u,selected(0x{resume}u,s.image));run_e8900(s);'
        if caller.count(line) != 1:
            raise ValueError(f'Canonical Combat Action E8900 call at {site} changed')
    require_selected_identity(canonical, original, {RESOLVER})
    return re.sub(r'selected\((0x[0-9a-f]+u),s\.image\)', r'\1',
                  ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original))


def bound_owner(reference):
    if (digest(reference) != PREPARED or not reference.startswith(OPEN)
            or tuple(CALLBACK.findall(reference)) != SITES or reference.count('s.pop();s.gp[4]+=0u;return;') != 2):
        raise ValueError('Prepared Combat Action E8900 predicate changed')
    for intrinsic, operation in (('mul', 'native_tu15_leaves::ordered_mul_ss'),
                                 ('add', 'native_world_leaves_detail::ordered_add_ss'),
                                 ('sub', 'native_tu15_leaves::ordered_difference_ss')):
        reference = reference.replace(f'_mm_{intrinsic}_ss(', f'halo2::{operation}(')
    return OPEN + HOOK + reference.removeprefix(OPEN)


def install(canonical, output):
    reference = prepare(canonical)
    bound = bound_owner(reference)
    owner = function(output, 'run_e8900')
    if output.count(owner) != 1:
        raise ValueError('Prepared Combat Action E8900 predicate owner changed')
    if owner == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if owner != reference or INCLUDE in output:
        raise ValueError('Prepared Combat Action E8900 predicate binding changed')
    return INCLUDE + output.replace(owner, bound, 1), [ENTRY]
