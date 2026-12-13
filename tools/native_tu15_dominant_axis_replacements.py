"""Bind the native dominant-axis body in its configured providers."""

from native_bsp_contact_visit_replacements import CALLBACK, digest, owner_body


LIVE_SUPPORT = 'source_run_physics_live_support_tu15'
AI_FRAME = 'source_run_ai_frame_tu15'
SHADOW_FRAME = 'source_run_shadow_frame_tu15'
DEATH_PHASE = 'source_run_death_object_phase_bodies_1_1'
LIVE_PIN = '1a1dbade62f42ab04cef433d1451a42da12aafff8a5a2d3a315dd9c2445fc27e'
FRAME_PIN = 'e1b8e879e7b9655d705bc7110f7a445a1605db587ad77ffb869097e75c67845e'
DEATH_PIN = 'a0a8f3c8f5b6f7c2473b00e98e958e6695e93ca367f89cb391d7999f920c50b5'
CALLERS = {
    LIVE_SUPPORT: ('1212e3', '14cf5c', '1808a6', '1f6447'),
    AI_FRAME: ('14cf5c', '202800'),
    SHADOW_FRAME: ('14cf5c',),
    DEATH_PHASE: ('14bb7c',),
}


def install(canonical, prepared, owner, *, literal):
    from specialize_native_operands import CALL, CASE, MAPPING

    legacy = owner == DEATH_PHASE
    entry, state = ('121f70', 'State') if legacy else ('123210', 'WorldState')
    original = owner_body(canonical, entry, state)
    current = owner_body(prepared, entry, state)
    pin = DEATH_PIN if legacy else LIVE_PIN if owner == LIVE_SUPPORT else FRAME_PIN
    if digest(original) != pin or len(CALLBACK.findall(original)) != 31:
        raise ValueError(f'Canonical dominant-axis body changed in {owner}')
    call = f'run_{entry}(s);'
    public = f'case 0x{entry}u:{call}break;'
    if owner == LIVE_SUPPORT:
        dispatch = f'case 0x{entry}u:{call}return;'
    else:
        target = f'0x{entry}u' if legacy else f'selected(0x{entry}u,s.image)'
        dispatch = f'if(target=={target}){{{call}return;}}'
    callers = CALLERS[owner]
    if (canonical.count(public) != 1 or canonical.count(dispatch) != 1 or
            canonical.count(call) != 2 + len(callers) or
            any(canonical.count(f's.push(0x{pc}u,') != 1 or
                call not in canonical.split(f's.push(0x{pc}u,', 1)[1].split('\n', 1)[0]
                for pc in callers) or prepared.count(public) != 1):
        raise ValueError(f'Dominant-axis routes changed in {owner}')

    expected = original
    operands = CALL.findall(original)
    if operands:
        mapping, = MAPPING.finditer(canonical)
        addresses = dict(CASE.findall(mapping['cases']))
        if any(addresses.get(address) != address for address, _ in operands):
            raise ValueError(f'Dominant-axis operand layout changed in {owner}')
        if literal:
            expected = CALL.sub(lambda match: match[1] + 'u', expected)
    if literal:
        expected = CALLBACK.sub(r's.instruction_literal(\1);', expected)
    if current != expected:
        raise ValueError(f'Prepared dominant-axis body changed in {owner}: {digest(current)}')

    wrapper = (current.split('\n', 1)[0] + '\n'
               f'    halo2::native_tu15_dominant_axis::select<{str(literal).lower()}, 0x{entry}u>(s);\n}}')
    include = '#include "physics/runtime/native_tu15_dominant_axis.hpp"\n'
    return include + prepared.replace(current, wrapper, 1), {
        entry: dict(owner=owner, original_body_sha256=pin, observation_sites=31,
                    literal_callbacks=literal, reference_body_retained=False),
    }
