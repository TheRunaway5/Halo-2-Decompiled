"""Bind the native TU1.5 Lens Draw device snapshot and its real continuation."""

from native_lens_draw_device_state_replacements import CALLBACK, CANONICAL_PIN, OWNER
from native_lens_draw_packet_publication_replacements import DETAIL as COPY_DETAIL, ITERATION
from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "rendering/effects/native_tu15_lens_draw_device_snapshot.hpp"\n'
DETAIL = 'halo2::native_lens_draw_device_snapshot'
ENTRY = 'L4045a7: '
JOIN = 'L4045c8: '
PREPARED_PIN = '33e288547289c2ee019a91a119e25e4c7438d34b0c73e72f75900f69cbf1b3b6'
CANONICAL_PHASE_PIN = '31fb727ae596448f943d5548cf4f227ebc54b032a85a2abdf53e51c628f38884'
SITES = ('4045a7','4045ab','4045ac','4045ae','4045b3','4045b5','4045ba','4045bc','4045c2')
INGRESS_CALL = ('s.instruction_literal(0x4045a2u); {const auto target=0x404bc0u;'
                's.push(0x4045a2u,0x4045a7u);dispatch(s,target,0x4045a2u,false);}')


def install(canonical, prepared):
    original = function(canonical,OWNER)
    if (digest(original) != CANONICAL_PIN or original.count(ENTRY) != 1 or original.count(JOIN) != 1 or
            digest(original.split(ENTRY,1)[1].split(JOIN,1)[0]) != CANONICAL_PHASE_PIN):
        raise ValueError('Canonical Lens Draw device-snapshot owner changed')
    owner = function(prepared,OWNER)
    if (prepared.count(owner) != 1 or INCLUDE in prepared or owner.count(ENTRY) != 1 or
            owner.count(JOIN) != 1 or owner.count('goto L4045a7;') != 2 or
            owner.count('goto L4045c8;') != 1 or owner.count(INGRESS_CALL) != 1):
        raise ValueError('Prepared Lens Draw device-snapshot route changed')
    head, remainder = owner.split(ENTRY,1)
    phase, tail = remainder.split(JOIN,1)
    old_copy = ITERATION.format(pc='4045ba')
    if (digest(phase) != PREPARED_PIN or tuple(CALLBACK.findall(phase)) != SITES or
            phase.count(old_copy) != 1 or phase.count('s.push(') != 1 or
            not tail.startswith('s.instruction_literal(0x4045c8u);')):
        raise ValueError('Prepared Lens Draw device-snapshot phase changed')
    phase = (phase.replace(old_copy,f'{COPY_DETAIL}::copy_word(s,0x4045bau);',1)
             .replace('s.push(','halo2::native_two_bone_solve::push_word(s,',1))
    replacement = (head + ENTRY.rstrip() + '\n'
        f'    if ({DETAIL}::run(s)) goto L4045c8;\n'
        + phase + JOIN + tail)
    return INCLUDE + prepared.replace(owner,replacement,1)
