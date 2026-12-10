"""Bind the direct 186578 call to the original 1CE080 owner."""

import native_combat_action_1864e0_contact_controls_replacements as controls
import native_combat_action_1864e0_contact_query_replacements as query


ENTRY = '186578'
INCLUDE = '#include "physics/runtime/native_tu15_combat_action_1864e0_mask_call.hpp"\n'
DETAIL = 'halo2::native_tu15_combat_action_1864e0_mask_call'
CANONICAL_CHILD = 'c8ee403bde5b5ddd0b94554d9c0fcf0dc267210d47aa21b73a55ad73b8edcea7'
PREPARED_CHILD = 'e2b0395193d4524d1ceb710af594b6edd4556c769e1e92513db30b4be9574f55'
RETAINED = query.CHILD_SITE.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
BOUND = (f'{query.CHILD}:\n'
         f'    if ({DETAIL}::enabled(s.image)) {{\n'
         f'        {DETAIL}::run(s, run_1ce080);\n'
         f'        goto {controls.POST_CALL};\n'
         '    }\n' + RETAINED + '\n')


def install(canonical, output):
    raw = query.function(canonical, 'run_' + query.OWNER)
    owner = query.function(output, 'run_' + query.OWNER)
    child = query.function(output, 'run_1ce080')
    if (query.digest(raw) != query.CANONICAL or
            query.digest(query.function(canonical, 'run_1ce080')) != CANONICAL_CHILD):
        raise ValueError('Combat Action 186578 caller or direct 1CE080 child changed')
    if query.digest(child) != PREPARED_CHILD:
        from native_combat_action_1ce080_fp_mask_replacements import bind, reference
        if child != bind(reference(canonical)):
            raise ValueError('Combat Action 186578 direct 1CE080 child changed')
    post_call, _ = controls.bound_stages(*controls.references(canonical))
    if output.count(owner) != 1 or owner.count(post_call) != 1:
        raise ValueError('Combat Action 186578 direct return continuation changed')
    if owner.count('\n' + BOUND + post_call) == 1 and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    raw_call = '\n' + controls.CALLER + post_call
    if owner.count(raw_call) != 1 or INCLUDE in output:
        raise ValueError('Prepared Combat Action 186578 transaction changed')
    bound_owner = owner.replace(raw_call, '\n' + BOUND + post_call, 1)
    return INCLUDE + output.replace(owner, bound_owner, 1), [ENTRY]
