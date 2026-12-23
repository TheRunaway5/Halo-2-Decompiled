"""Authenticate the Effect owner's complete145560 helper and actual entry routes."""
import hashlib
from native_effect_slot_scan_replacements import body,ROUTE_PINS

OWNER_PIN='caa5772deb91b7f4837f8f1ba4b86b956552e55edfaad237fff5d2f85f35e68b'
PREFIX='\n    if(halo2::native_effect_transform_product_detail::try_native(m,a,s,o))return;'
INCLUDE='#include "native_tu15_effect_transform_product.hpp"\n'


def canonical(value):
    start=value.index('{')+1
    value=value[:start]+value[start+len(PREFIX):]if value[start:].startswith(PREFIX)else value
    for name in ('mul_ss','mul_ps','add_ps'):
        value=value.replace('halo2::native_tu15_leaves::ordered_'+name+'(', '_mm_'+name+'(')
    return value


# The committed BBE00 bridge (7be312e73) and census hook (ce53aa8b5)
# arrived after the original route and helper pins. Authenticate today's
# complete bodies AND the historical bodies with only those changes undone.
DISPATCH_PIN='710a69850402bb56ba0939dc0271df5389471ed064eb30ec58cb7ffa7e7e05cf'
CENSUS_PIN='e19dba7d60e5b74096966fd2a3d18c55cce27d39db0e7a341d4d062cef831f5c'
ORIGIN_BRIDGE='''    else if(entry==0xbbe00u) {
        if(!native_weapon_effect_origin_tu15_bridge(m,a,s,o,false))effect_origin(m,a,o,s);
    }'''
ORIGIN_PREVIOUS='    else if(entry==0xbbe00u)effect_origin(m,a,o,s);'
CENSUS_HOOK='if(s.instruction&&!halo2::native_census_detail::skip_report(s,pc))s.instruction(pc);'
CENSUS_PREVIOUS='if(s.instruction)s.instruction(pc);'


def checked_transition(source, pin, replacement, previous, previous_pin):
    if source.count(replacement)!=1 or hashlib.sha256(source.encode()).hexdigest()!=pin:
        return False
    return hashlib.sha256(source.replace(replacement,previous,1).encode()).hexdigest()==previous_pin


def install_owner(header,dispatch):
    route='native_weapon_effect_dispatch_tu15_run'
    owns='native_weapon_effect_dispatch_tu15_owns_entry'
    if not checked_transition(body(dispatch,route),DISPATCH_PIN,ORIGIN_BRIDGE,ORIGIN_PREVIOUS,ROUTE_PINS[route]):
        raise ValueError('Complete Effect transform entry route drift '+route)
    if hashlib.sha256(body(dispatch,owns).encode()).hexdigest()!=ROUTE_PINS[owns]:
        raise ValueError('Complete Effect transform entry route drift '+owns)
    current=body(header,'marker_transform_product');original=canonical(current)
    if not checked_transition(original,CENSUS_PIN,CENSUS_HOOK,CENSUS_PREVIOUS,OWNER_PIN):
        raise ValueError('Complete145560 Effect transform helper body drift')
    # Retain each diagnostic observation, but require two-address SSE operand
    # order even when the compiler could otherwise commute NaN payloads.
    for name in ('mul_ss','mul_ps','add_ps'):
        original=original.replace('_mm_'+name+'(', 'halo2::native_tu15_leaves::ordered_'+name+'(')
    start=original.index('{')+1
    return header.replace(current,original[:start]+PREFIX+original[start:],1)
