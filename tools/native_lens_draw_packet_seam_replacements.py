"""Bind the genuine TU1.5 Lens Draw 4000D0 handoff and bypass."""

from native_lens_draw_device_state_replacements import CALLBACK, CANONICAL_PIN, OWNER
from native_lens_draw_device_snapshot_replacements import JOIN
from native_lens_draw_packet_publication_replacements import ENTRY as PACKET_ENTRY
from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "rendering/effects/native_tu15_lens_draw_packet_seam.hpp"\n'
DETAIL = 'halo2::native_lens_draw_packet_seam'
ENTRY = JOIN
CONTINUATION = PACKET_ENTRY.rstrip()
CANONICAL_PHASE_PIN = 'e4c654fe5306649f27e725524a693b8322cb19bfef4333c4a0d209666da05f09'
PREPARED_PIN = '6207dd466ac17235549611518681de308e66deebda54fdb1142902e41ef86da3'
SITES = ('4045c8','4045cc','4045ce','4045d0','4045d2')
CALL = 's.push(0x4045d2u,0x4045d7u);run_4000d0(s);'
ATOMIC_CALL = 'halo2::native_two_bone_solve::push_word(s,0x4045d2u,0x4045d7u);run_4000d0(s);'
CHILD = '[](auto &v) { run_4000d0(v); }'


def phase(owner, entry):
    return owner.split(entry,1)[1].split(CONTINUATION,1)[0]


def install(canonical, prepared):
    original = function(canonical,OWNER)
    if (digest(original) != CANONICAL_PIN or original.count(ENTRY) != 1 or
            digest(phase(original,ENTRY)) != CANONICAL_PHASE_PIN):
        raise ValueError('Canonical Lens Draw allocator handoff changed')
    owner = function(prepared,OWNER)
    join = CONTINUATION.removesuffix(':')
    if (prepared.count(owner) != 1 or INCLUDE in prepared or owner.count(ENTRY) != 1 or
            owner.count(PACKET_ENTRY+'\n') != 1 or owner.count('goto L4045c8;') != 2 or
            owner.count(f'goto {join};') != 1 or owner.count(CALL) != 1):
        raise ValueError('Prepared Lens Draw allocator ingress changed')
    current = phase(owner,ENTRY)
    if digest(current) != PREPARED_PIN or tuple(CALLBACK.findall(current)) != SITES:
        raise ValueError('Prepared Lens Draw allocator branch changed')
    route = f'    if ({DETAIL}::run(s,{CHILD})) goto {join};\n'
    replacement = ENTRY.rstrip()+'\n'+route+current.replace(CALL,ATOMIC_CALL,1)
    return INCLUDE + prepared.replace(owner,owner.replace(ENTRY+current,replacement,1),1)
