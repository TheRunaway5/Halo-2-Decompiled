"""Bind the authenticated zero-state Lens Draw path and its three child calls."""

from native_lens_draw_device_state_replacements import CALLBACK, CANONICAL_PIN, OWNER, POSITIVE, ZERO
from native_lens_draw_device_growth_replacements import DETAIL as GROWTH, SHIFT
from native_model_marker_lookup_replacements import digest, function


INCLUDE = '#include "rendering/effects/native_tu15_lens_draw_zero_state.hpp"\n'
DETAIL = 'halo2::native_lens_draw_zero_state'
ENTRY = f'{ZERO}: '
END = f'{POSITIVE}:'
CANONICAL_ANCHOR = 'if(s.services.instruction){s.services.instruction(0x4044ccu);}'
CANONICAL_PHASE_PIN = '66e7c3238b612d2ff7f982b1fcb193c53c86c5085e833f2361d4657d0b2483fc'
PREPARED_PIN = '32f8829733ae1211d6dea18e5282aa6a0acb33da02e534bcb96156dda0843616'
SITES = ('4044cc','4044d2','4044d8','4044de','4044e0','4044e6','4044e8','4044ea','4044ef',
         '4044f4','4044fa','4044fb','404500','404502','404505','404507','40450c','40450e','404510',
         '404511','404516','404518','40451d','404523','40452a','40452d','40452f','404530','404531')
CALLS = (
    'target=0x3ff7a0u;s.push(0x4044fbu,0x404500u);dispatch(s,target,0x4044fbu,false);',
    'target=0x404bc0u;s.push(0x404511u,0x404516u);dispatch(s,target,0x404511u,false);',
    's.push(0x404518u,0x40451du);run_4000d0(s);',
)
SERVICE = '[](auto &v,std::uint32_t target,std::uint32_t site) { dispatch(v,target,site,false); }'
ALLOCATE = '[](auto &v) { run_4000d0(v); }'


def phase(owner, entry):
    return owner.split(entry,1)[1].split(END,1)[0]


def install(canonical, prepared):
    original = function(canonical,OWNER)
    if (digest(original) != CANONICAL_PIN or original.count(CANONICAL_ANCHOR) != 1 or
            digest(CANONICAL_ANCHOR+phase(original,CANONICAL_ANCHOR)) != CANONICAL_PHASE_PIN):
        raise ValueError('Canonical Lens Draw zero-state path changed')
    owner = function(prepared,OWNER)
    if (prepared.count(owner) != 1 or INCLUDE in prepared or owner.count(ENTRY) != 1 or
            owner.count(END) != 1 or owner.count(f'goto {ZERO};') != 1):
        raise ValueError('Prepared Lens Draw zero-state route changed')
    current = phase(owner,ENTRY)
    if (digest(current) != PREPARED_PIN or tuple(CALLBACK.findall(current)) != SITES or
            current.count(SHIFT) != 1 or current.count('s.push(') != 5 or
            any(current.count(call) != 1 for call in CALLS)):
        raise ValueError('Prepared Lens Draw zero-state phase or child changed')
    reference = current.replace(SHIFT,f'{GROWTH}::half(s,s.reg(1,4,0))',1).replace(
        's.push(','halo2::native_two_bone_solve::push_word(s,')
    route = f'    if ({DETAIL}::run(s,{SERVICE},{ALLOCATE})) return;\n'
    replacement = ENTRY.rstrip()+'\n'+route+reference
    return INCLUDE + prepared.replace(owner,owner.replace(ENTRY+current,replacement,1),1)
