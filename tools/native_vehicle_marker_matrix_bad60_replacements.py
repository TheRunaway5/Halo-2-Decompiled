"""Authenticate the vehicle BAD60 callback projection in its existing route."""

from hashlib import sha256
import re


INCLUDE = '#include "physics/vehicles/vehicle_marker_matrix_instruction.hpp"\n'
OWNER = re.compile(r'^static void run_b9c20\(MotionState &s\) \{.*?^\}', re.M | re.S)
RAW_PIN = '34e07f5b74c320ca0365434f1a91517485f6b4e7f177e6ac683b9ad9e9ba2336'
PREPARED_PIN = '730bde07769c5cc81079a8b5628ab23b801bd92b3e169e2608afe21f6e3d1d5a'
REFERENCE = ('if(s.services.instruction)services.instruction=[&](auto pc){'
             's.services.instruction(pc>=0xbad60u && pc<=0xbaf05u?pc-0x1140u:pc);};')
FORWARD = ('if(s.services.instruction)'
           'services.instruction=halo2::VehicleMarkerMatrixInstruction{s.services};')
CHILD = """if(s.services.required_owner)services.required_owner=[&](auto &memory,const auto &call,auto &state,const auto &){
            auto canonical=call;if(canonical.instruction>=0xbad60u && canonical.instruction<=0xbaf05u)canonical.instruction-=0x1140u;
            s.services.required_owner(memory,canonical,state,s.observe);
        };"""
CHILD_FORWARD = ('if(s.services.required_owner)'
                 'services.required_owner=halo2::VehicleMarkerMatrixCall{s.services,s.observe};')
DISPATCH = re.compile(r'^void source_run_physics_vehicle_motion_runtime\(M &m,.*?'
                      r'^if\(call.target==[^\n]+source_run_physics_vehicle_motion_runtime'
                      r'\(memory,0xb9b90u,[^\n]+\n', re.M | re.S)
DISPATCH_PIN = 'd7f6534e9c212c86e0d9f705968de5c9d335529b3f2896e15225203941726e3a'
LITERAL_DISPATCH_PIN = '4321598cec2d78bb96afc970f593f64c3c321577441d5f0cdd589285849c5035'


def install(canonical, prepared):
    original, current = OWNER.search(canonical), OWNER.search(prepared)
    dispatch, active = DISPATCH.search(canonical), DISPATCH.search(prepared)
    if (not dispatch or not active or sha256(dispatch[0].encode()).hexdigest() != DISPATCH_PIN
            or sha256(active[0].encode()).hexdigest() not in (DISPATCH_PIN, LITERAL_DISPATCH_PIN)):
        raise ValueError('Vehicle BACD0 child dispatch changed')
    if (not original or sha256(original[0].encode()).hexdigest() != RAW_PIN
            or original[0].count(REFERENCE) != 1
            or any(canonical.count(route) != 1 for route in (
                'case 0xb9c20u:return 0xbad60u;', 'case 0xb9c20u:run_b9c20(s);break;'))):
        raise ValueError('Vehicle BAD60 caller or entry map changed')
    if not current:
        raise ValueError('Vehicle BAD60 prepared caller missing')
    if current[0].count(FORWARD) == 1 and prepared.count(INCLUDE) == 1:
        unbound = current[0].replace(FORWARD, REFERENCE, 1).replace(CHILD_FORWARD, CHILD, 1)
        if current[0].count(CHILD_FORWARD) == 1 and sha256(unbound.encode()).hexdigest() == PREPARED_PIN:
            return prepared, []
    if (sha256(current[0].encode()).hexdigest() != PREPARED_PIN
            or current[0].count(REFERENCE) != 1 or current[0].count(CHILD) != 1 or INCLUDE in prepared):
        raise ValueError('Vehicle BAD60 prepared callback projection changed')
    bound = current[0].replace(REFERENCE, FORWARD, 1).replace(CHILD, CHILD_FORWARD, 1)
    return INCLUDE + prepared[:current.start()] + bound + prepared[current.end():], []
