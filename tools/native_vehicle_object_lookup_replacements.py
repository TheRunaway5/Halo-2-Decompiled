"""Bind the authenticated VehicleEnvironment lookup to the native implementation."""
import hashlib,re
from pathlib import Path
INCLUDE='#include "physics/vehicles/native_tu15_vehicle_object_lookup_owner.hpp"\n'
HEADER='void run_bcdf0(MathState &s) {'
LEGACY_PREFIX='\n if(halo2::native_vehicle_object_lookup_owner_detail::bridge(s))return;'
CALL='\n    halo2::native_vehicle_object_lookup_owner_detail::run(s);'
DIRECT_BODY=HEADER+CALL+'\n}'
REFERENCE=Path(__file__).resolve().parents[1]/'tests/reference/source_vehicle_object_type_tu15_reference.inc'
SOURCE_PIN='d68c9ad2f8e26a2e6ef70c3b40c19ae80b970ccacdb23f4199f75b852b276eae'
BODY_PIN='0b00de7a5443ca306ccdc00399f92a82e90f9ce380177cf2468010b578fc4355'
PATTERN=re.compile(r'^void run_bcdf0\(MathState &s\) \{.*?^\}',re.M|re.S)
def digest(value):return hashlib.sha256(value.encode()).hexdigest()
def canonical_body(body):
    if body==DIRECT_BODY:
        body=REFERENCE.read_text().removesuffix('\n')
    elif LEGACY_PREFIX in body:
        if body.count(LEGACY_PREFIX)!=1 or not body.startswith(HEADER+LEGACY_PREFIX):raise ValueError('Vehicle lookup prefix is not at the exact entry')
        body=body.replace(LEGACY_PREFIX,'',1)
    if 'native_vehicle_object_lookup_owner_detail'in body or digest(body)!=BODY_PIN:
        raise ValueError('Complete VehicleEnvironment raw lookup changed')
    return body
def authenticate(source):
    if 'void source_run_physics_vehicle_environment_state_runtime('not in source:
        if INCLUDE in source or 'native_vehicle_object_lookup_owner_detail'in source:raise ValueError('Vehicle lookup owner missing')
        return None
    values=PATTERN.findall(source)
    if len(values)!=1:raise ValueError('Missing/ambiguous complete VehicleEnvironment lookup')
    installed=values[0]
    body=canonical_body(installed)
    native=int(installed==DIRECT_BODY)
    legacy=int(LEGACY_PREFIX in installed)
    if (source.count(INCLUDE)!=native+legacy or
        source.count('halo2::native_vehicle_object_lookup_owner_detail::run')!=native or
        source.count('halo2::native_vehicle_object_lookup_owner_detail::bridge')!=legacy):
        raise ValueError('Partial, external or duplicate VehicleEnvironment native overlay')
    original=source.replace(values[0],body,1).replace(INCLUDE,'',1)
    if digest(original)!=SOURCE_PIN:raise ValueError('Complete VehicleEnvironment source/public/context changed')
    return values[0],body
def replace_vehicle_object_lookup(source):
    found=authenticate(source)
    if found is None:return source
    original,_=found
    if original==DIRECT_BODY:return source
    result=INCLUDE+source.replace(original,DIRECT_BODY,1).replace(INCLUDE,'',1)
    authenticate(result);return result
def remove_vehicle_object_lookup(source):
    found=authenticate(source)
    if found is None:return source
    original,body=found;return source.replace(original,body,1).replace(INCLUDE,'',1)
def installed_entries(source):
    found=authenticate(source)
    if found is None or found[0]!=DIRECT_BODY:raise ValueError('VehicleEnvironment native lookup not installed')
    return ['bcdf0']
