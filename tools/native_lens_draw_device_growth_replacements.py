"""Bind the genuine original Lens Draw 404BC0 device-growth call."""

from native_lens_draw_device_state_replacements import CALLBACK, CANONICAL_PIN, OWNER
from native_lens_draw_device_setup_replacements import FALL_LABEL, BRANCH_LABEL
from native_lens_draw_device_snapshot_replacements import INGRESS_CALL
from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "rendering/effects/native_tu15_lens_draw_device_growth.hpp"\n'
DETAIL = 'halo2::native_lens_draw_device_growth'
ENTRY = f'{FALL_LABEL}: '
CONTINUATION = f'{BRANCH_LABEL}:'
CANONICAL_ANCHOR = 'if(s.services.instruction){s.services.instruction(0x404598u);}'
CANONICAL_PHASE_PIN = 'c6ccee2c3800b721adfd01a9affae7009be865acba2cee402d6b7055eb373d5d'
PREPARED_PIN = 'c068d98d58bb602124973e8603ecb24b6097ec9ad714ffefa5ff9c6fe107b699'
SITES = ('404598','40459d','40459f','4045a1','4045a2')
CHILD = '[](auto &v) { dispatch(v,0x404bc0u,0x4045a2u,false); }'
SHIFT = 's.flags.right(s.reg(1,4,0),0x1u,4,false)'
REFERENCE_CALL = INGRESS_CALL.replace('s.push(0x4045a2u,',
    'halo2::native_two_bone_solve::push_word(s,0x4045a2u,')


def phase(owner, entry):
    return owner.split(entry,1)[1].split(CONTINUATION,1)[0]


def install(canonical, prepared):
    original = function(canonical,OWNER)
    if (digest(original) != CANONICAL_PIN or original.count(CANONICAL_ANCHOR) != 1 or
            digest(CANONICAL_ANCHOR+phase(original,CANONICAL_ANCHOR)) != CANONICAL_PHASE_PIN):
        raise ValueError('Canonical Lens Draw growth branch changed')
    owner = function(prepared,OWNER)
    if (prepared.count(owner) != 1 or INCLUDE in prepared or owner.count(ENTRY) != 1 or
            owner.count(CONTINUATION+'\n') != 1 or owner.count(f'goto {FALL_LABEL};') != 1 or
            owner.count(f'goto {BRANCH_LABEL};') != 2 or owner.count(INGRESS_CALL) != 1):
        raise ValueError('Prepared Lens Draw growth ingress or child changed')
    current = phase(owner,ENTRY)
    if (digest(current) != PREPARED_PIN or tuple(CALLBACK.findall(current)) != SITES or
            current.count(SHIFT) != 1 or current.count('s.push(') != 2):
        raise ValueError('Prepared Lens Draw growth instructions changed')
    reference = current.replace(SHIFT,f'{DETAIL}::half(s,s.reg(1,4,0))',1).replace(
        's.push(','halo2::native_two_bone_solve::push_word(s,',2)
    route = f'    if ({DETAIL}::run(s,{CHILD})) goto {BRANCH_LABEL};\n'
    replacement = ENTRY.rstrip()+'\n'+route+reference
    return INCLUDE + prepared.replace(owner,owner.replace(ENTRY+current,replacement,1),1)
