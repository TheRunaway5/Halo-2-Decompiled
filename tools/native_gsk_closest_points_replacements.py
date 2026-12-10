"""Authenticate TU1.5 World 30D350 while retaining both original entry routes."""

import re

from native_model_marker_lookup_replacements import digest, function


ENTRY = '30d350'
OWNER = '309860'
ORIGINAL = 'a554136aa7f51ba787737e238afec96e8cab2fa11d0a11380b1aac0cb50eae79'
PREPARED = '0f2daf4e62d613f2d10619e1dc945ac4e488df0d8b82448d99c48da37e280b22'
INCLUDE = '#include "physics/runtime/native_tu15_gsk_closest_points.hpp"\n'
DETAIL = 'halo2::native_gsk_closest_points'
HEADER = 'static void run_309860(ObservedWorldState &s) {\n'
HOOK = f'    if ({DETAIL}::enabled(s)) {{ {DETAIL}::run(s); return; }}\n'
SITES = re.compile(r'\.instruction\(world_observation_pc\(0x([0-9a-f]+)u,0x([0-9a-f]+)u,s\)\)')


def authenticate(canonical):
    owner = function(canonical,'run_' + OWNER)
    if (digest(owner) != ORIGINAL or not owner.startswith(HEADER) or
            canonical.count('case 0x309860u:return 0x30d350u;') != 1 or
            canonical.count('case 0x309860u:run_309860(s);break;') != 1 or
            canonical.count('if(target==selected(0x309860u,s.image)){run_309860(s);return;}') != 1):
        raise ValueError('Canonical World closest-point owner or selected routing changed')
    sites = SITES.findall(owner)
    if (len(sites) != 45 or len(set(sites)) != 45 or
            any(int(actual,16)-int(disc,16)!=0x3af0 for disc,actual in sites)):
        raise ValueError('Canonical World closest-point observation PCs changed')
    return owner


def prepared(reference):
    original = 'selected(0x418ae0u,s.image)'
    if reference.count(original) != 1:
        raise ValueError('Canonical World closest-point sign mask changed')
    reference = reference.replace(original,'(s.image==SourcePhysicsContactImage::MapPack11?0x418ae0u:0x461960u)',1)
    if digest(reference) != PREPARED:
        raise ValueError('Prepared World closest-point owner changed')
    return reference


def install(canonical, output):
    reference = prepared(authenticate(canonical))
    owner = function(output,'run_' + OWNER)
    if (output.count(owner) != 1 or output.count('case 0x309860u:run_309860(s);break;') != 1 or
            output.count('if(target==(s.image==SourcePhysicsContactImage::MapPack11?0x309860u:0x30d350u)){run_309860(s);return;}') != 1):
        raise ValueError('Prepared World closest-point owner lost its selected route')
    bound = reference.replace(HEADER,HEADER+HOOK,1)
    if owner == bound and output.count(INCLUDE) == 1:
        return output,[ENTRY]
    if owner != reference or INCLUDE in output:
        raise ValueError('Prepared World closest-point owner drift')
    return INCLUDE+output.replace(owner,bound,1),[ENTRY]
