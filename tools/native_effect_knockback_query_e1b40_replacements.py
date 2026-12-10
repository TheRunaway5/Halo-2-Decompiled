"""Bind the complete TU1.5 E1B40 query while retaining its genuine BBE00 provider."""

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'e1b40'
INCLUDE = '#include "physics/runtime/native_tu15_effect_knockback_query_e1b40.hpp"\n'
BRIDGE = ('    if (halo2::native_tu15_effect_knockback_query_e1b40::run(s,\n'
          '        [](auto &value) { run_bbe00(value); })) return;\n')
ORIGINAL = 'd56f4acb78cf81ec4157ad11f93eaf2a53bea5d996767750c4074f2f28aa2df7'
CHILD = '8df0865a180e0d2b603f672504836160bdf73bbf523bec7c4d66799e99ec5414'
PREPARED = '6c99c6b70578db59294326d1c8fd13f23a1cb3550123925f4ad9b0d077d8d795'
GROUPED = '8271dcdd53bc955e24a3760b42fb07d714bbaf2076dd29ef255ff1fdb22c91b0'
CALL = 's.push(0xe1b77u,0xe1b7cu);run_bbe00(s);'
ROUTES = ('s.push(0xdf441u,0xdf446u);run_e1b40(s);',
          's.push(0xe2694u,0xe2699u);run_e1b40(s);',
          'case 0xe1b40u:run_e1b40(s);break;')
SITES = ('e1b40','e1b46','e1b49','e1b4a','e1b4b','e1b4f','e1b50','e1b52','e1b54','e1b5a',
         'e1b5d','e1b61','e1b63','e1b69','e1b6f','e1b72','e1b73','e1b77','e1b7c','e1b83',
         'e1b85','e1b8d','e1b92','e1b97','e1b9d','e1b9f','e1ba1','e1ba3','e1ba7','e1baa',
         'e1bae','e1bb4','e1bb5','e1bb6','e1bb9','e1bba','e1bbb','e1bbe','e1bc6','e1bce',
         'e1bd6','e1bde','e1be6','e1bee','e1bf2','e1bf6','e1bfa','e1c00','e1c01','e1c02',
         'e1c05','e1c06','e1c07')


def bound_owner(reference):
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES or
            reference.count(CALL) != 1 or reference.count('s.push(') != 5):
        raise ValueError('Prepared E1B40 query, genuine BBE00 call or observation sequence changed')
    rollback = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    for original, ordered in (('_mm_add_ss(', 'halo2::native_world_leaves_detail::ordered_add_ss('),
                              ('_mm_mul_ss(', 'halo2::native_tu15_leaves::ordered_mul_ss('),
                              ('_mm_sub_ss(', 'halo2::native_tu15_leaves::ordered_difference_ss(')):
        rollback = rollback.replace(original, ordered)
    start = rollback.index('{\n') + 2
    return rollback[:start] + BRIDGE + rollback[start:]


def install(canonical, output):
    if 'void source_run_physics_live_support_tu15(' not in canonical:
        return output, []
    original = function(canonical, 'run_e1b40')
    current = function(output, 'run_e1b40')
    if (digest(original) != ORIGINAL or digest(function(canonical, 'run_bbe00')) != CHILD or
            any(canonical.count(route) != 1 for route in ROUTES) or output.count(current) != 1):
        raise ValueError('Canonical E1B40 query or its public and internal call routes changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original)
    bound = bound_owner(reference)
    if current == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if digest(current) not in (PREPARED, GROUPED) or INCLUDE in output:
        raise ValueError('Prepared E1B40 body does not match its authenticated owner')
    return INCLUDE + output.replace(current, bound, 1), [ENTRY]
