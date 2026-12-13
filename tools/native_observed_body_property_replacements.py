"""Bind Havok World property append at the original callable boundaries."""

from native_bsp_contact_visit_replacements import digest, owner_body


ENTRY = '318a90'
OWNER = 'source_run_physics_world_runtime'
BODY_SHA256 = '5a668fd89819e089dd7072622b2a2ef93262d8382feb6f5c80c75484ca7d830f'


def install(canonical, prepared, *, literal):
    from specialize_native_operands import CALL

    original = owner_body(canonical, ENTRY, 'ObservedWorldState')
    body = owner_body(prepared, ENTRY, 'ObservedWorldState')
    public = 'case 0x318a90u:run_318a90(s);break;'
    raw_dispatch = 'if(target==selected(0x318a90u,s.image)){run_318a90(s);return;}'
    selected_dispatch = ('if(target==(s.image==SourcePhysicsContactImage::MapPack11?'
                         '0x318a90u:0x31c5e0u)){run_318a90(s);return;}')
    mappings = ('case 0x2df780u:return 0x2e3250u;', 'case 0x318a90u:return 0x31c5e0u;',
                'case 0x318acdu:return 0x31c61du;')
    if (digest(original) != BODY_SHA256 or original.count('s.services.instruction(') != 35 or
            canonical.count(raw_dispatch) != 1 or
            prepared.count(selected_dispatch if literal else raw_dispatch) != 1 or
            any(canonical.count(mapping) != 1 for mapping in mappings) or
            any(text.count('run_318a90(s);') != 7 or text.count(public) != 1
                for text in (canonical, prepared))):
        raise ValueError('Original Havok body property append or its routing changed')

    expected = original
    if literal:
        expected = CALL.sub(lambda match: f'({match[2]}==SourcePhysicsContactImage::MapPack11?'
                            '0x318acdu:0x31c61du)', expected)
    if body != expected:
        raise ValueError(f'Prepared Havok body property append changed: {digest(body)}')

    wrapper = (body.split('\n', 1)[0] + '\n'
               '    halo2::native_observed_body_property::add(s, run_2df780);\n}')
    return '#include "physics/runtime/native_observed_body_property.hpp"\n' + prepared.replace(body, wrapper, 1), {
        ENTRY: dict(owner=OWNER, original_body_sha256=BODY_SHA256, observation_sites=35,
                    literal_callbacks=False, reference_body_retained=False),
    }
