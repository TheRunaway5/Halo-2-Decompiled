"""Bind the TU1.5 packed BSP leaf shared by world, AI and vehicle owners."""

import re

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body
from native_model_marker_lookup_replacements import function
from native_selected_operand_binding import require_selected_identity


ENTRY = '14cdb0'
INCLUDE = '#include "physics/runtime/native_observed_bsp_point_leaf.hpp"\n'
PUBLIC = 'case 0x14cdb0u:run_14cdb0(s);break;'
LIVE = 'source_run_physics_live_support_tu15'
AI = 'source_run_ai_frame_tu15'
VEHICLE = 'source_run_physics_vehicle_environment_state_runtime'
AI_RESOLVER = '5eab69b03c4be4556290b5ba3e7765897c12d0064ea5b20267317b365ea4a657'
VEHICLE_EDGE = ('if(call.target==0x14cdb0u){source_run_physics_vehicle_environment_state_runtime('
                'memory,0x14cdb0u,state,fp,services,observer);return;}')
OWNERS = {
    LIVE: ('ae6e28e1fe04b4c93b8268867d938250adfdf54426c0296f815db0d74de106b8', 13,
           'case 0x14cdb0u:run_14cdb0(s);return;', 'case 0x14cdb0u:run_14cdb0(s);return;'),
    AI: ('05f30a09868e72cfc4ce7a23ba34c915027d96c95c4f00cc13b5cd71a012836a', 8,
         'if(target==selected(0x14cdb0u,s.image)){run_14cdb0(s);return;}',
         'if(target==0x14cdb0u){run_14cdb0(s);return;}'),
    VEHICLE: ('7a5e6ddd66fd272b152536a41146a13ffb637f29ea23dc9591111d1fe4d48671', 2,
              VEHICLE_EDGE, VEHICLE_EDGE),
}


def install(canonical, output, owner, *, literal):
    from specialize_native_operands import CALL, group_literal_stack_pops

    pin, calls, dispatch, selected_dispatch = OWNERS[owner]
    if owner == VEHICLE:
        source, prepared = (function(text, 'run_'+ENTRY) for text in (canonical, output))
        instruction = re.compile(r'if\(s\.services\.instruction\)s\.services\.instruction\((0x[0-9a-f]+u)\);')
    else:
        source, prepared = (owner_body(text, ENTRY, 'WorldState') for text in (canonical, output))
        instruction = CALLBACK
    if (INCLUDE in output or digest(source) != pin or len(set(instruction.findall(source))) != 39 or
            canonical.count('run_14cdb0(s);') != calls or output.count(prepared) != 1):
        raise ValueError(f'Canonical TU1.5 point-to-BSP leaf changed in {owner}')
    if (canonical.count(PUBLIC) != 1 or output.count(PUBLIC) != 1 or canonical.count(dispatch) != 1 or
            output.count(selected_dispatch if literal else dispatch) != 1 or
            any(text.count(f'void {owner}(') != 1 for text in (canonical, output))):
        raise ValueError(f'TU1.5 point-to-BSP leaf dispatch changed in {owner}')
    if owner == AI:
        require_selected_identity(canonical, source, {AI_RESOLVER})
    if owner != AI and 'selected(' in source:
        raise ValueError(f'TU1.5 point-to-BSP leaf acquired a selected operand in {owner}')

    expected = source
    if literal:
        expected = CALL.sub(lambda match: match[1]+'u', expected)
        expected = instruction.sub(r's.instruction_literal(\1);', expected)
        expected, _ = group_literal_stack_pops(expected)
    if prepared != expected:
        raise ValueError(f'Prepared TU1.5 point-to-BSP leaf changed in {owner}: {digest(prepared)}')

    tag = 'true' if literal else 'false'
    wrapper = (prepared.split('\n', 1)[0]+'\n'
               f'    halo2::native_observed_bsp_point_leaf::run<{tag}>(s);\n}}')
    return INCLUDE+output.replace(prepared, wrapper, 1), {
        ENTRY: dict(owner=owner, original_body_sha256=pin, observation_sites=39,
                    literal_callbacks=literal, reference_body_retained=False)
    }
