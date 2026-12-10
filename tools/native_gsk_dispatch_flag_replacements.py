"""Bind the selected World 2E4F30 dispatcher flag through the existing 3038C0 child."""

import re

from native_model_marker_lookup_replacements import digest, function


ENTRY = '2e4f30'
OWNER = '2e1430'
CHILD = '2ffe20'
ORIGINAL = 'd58fb80aed94e4748bb2bcb7927121d099850b2c9a0e95cd918741a798e504a4'
PREPARED = 'fc59fdca5e7cd466a930c538dbc4ca898b0b5bf5355efed938aff9220d62e8c7'
ORIGINAL_CHILD = '4cb06d294d6f325ff3c91e99a42df394d4dd86eafc1f8657919bdd7689e4962d'
ACTIVE_CHILD = 'd9e71820efca5394399f26a3a11af9b6bcce591a1c45d938d9a41617bd48e67a'
INCLUDE = '#include "physics/runtime/native_tu15_gsk_dispatch_flag.hpp"\n'
DETAIL = 'halo2::native_gsk_dispatch_flag'
HEADER = 'static void run_2e1430(ObservedWorldState &s) {\n'
HOOK = f'    if ({DETAIL}::enabled(s)) {{ {DETAIL}::run(s,[&s] {{ run_2ffe20(s); }}); return; }}\n'
SITES = re.compile(r'\.instruction\(world_observation_pc\(0x([0-9a-f]+)u,0x([0-9a-f]+)u,s\)\)')
OPERANDS = {'2e13b0': '2e4eb0', '2e1467': '2e4f67'}


def authenticate(canonical):
    body = function(canonical,'run_' + OWNER)
    if (digest(body) != ORIGINAL or not body.startswith(HEADER) or body.count('run_2ffe20(s);') != 1 or
            digest(function(canonical,'run_' + CHILD)) != ORIGINAL_CHILD or
            any(canonical.count(f'case 0x{disc}u:return 0x{actual}u;') != 1
                for disc,actual in {OWNER:ENTRY,CHILD:'3038c0',**OPERANDS}.items()) or
            canonical.count(f'case 0x{OWNER}u:run_{OWNER}(s);break;') != 1 or
            canonical.count(f'if(target==selected(0x{OWNER}u,s.image)){{run_{OWNER}(s);return;}}') != 1):
        raise ValueError('Canonical World GSK flag or its child route changed')
    sites = SITES.findall(body)
    if (len(sites) != 23 or len(set(sites)) != 23 or
            any(int(actual,16)-int(disc,16)!=0x3b00 for disc,actual in sites)):
        raise ValueError('Canonical World GSK flag observation PCs changed')
    return body


def prepared(reference):
    for disc,actual in OPERANDS.items():
        operand = f'selected(0x{disc}u,s.image)'
        if reference.count(operand) != 1:
            raise ValueError('Canonical World GSK flag operand changed')
        reference = reference.replace(operand,f'(s.image==SourcePhysicsContactImage::MapPack11?0x{disc}u:0x{actual}u)',1)
    if digest(reference) != PREPARED:
        raise ValueError('Prepared World GSK flag owner changed')
    return reference


def install(canonical, output):
    reference = prepared(authenticate(canonical))
    body = function(output,'run_' + OWNER)
    if (output.count(body) != 1 or digest(function(output,'run_' + CHILD)) != ACTIVE_CHILD or
            output.count(f'case 0x{OWNER}u:run_{OWNER}(s);break;') != 1 or
            output.count(f'if(target==(s.image==SourcePhysicsContactImage::MapPack11?0x{OWNER}u:0x{ENTRY}u))'
                         f'{{run_{OWNER}(s);return;}}') != 1):
        raise ValueError('Prepared World GSK flag lost its selected route or genuine child')
    bound = reference.replace(HEADER,HEADER+HOOK,1)
    if body == bound and output.count(INCLUDE) == 1:
        return output,[ENTRY]
    if body != reference or INCLUDE in output:
        raise ValueError('Prepared World GSK flag owner drift')
    return INCLUDE+output.replace(body,bound,1),[ENTRY]
