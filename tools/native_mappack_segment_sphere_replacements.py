"""Bind the fixed MapPack11 sphere query through SegmentCollision's original ABI."""

import re

from native_model_marker_lookup_replacements import digest, function


ENTRY = '11fd00'
OWNER = 'source_run_segment_collision_bodies_1_1'
INCLUDE = '#include "physics/runtime/native_tu15_observed_segment_sphere.hpp"\n'
BODY_PIN = '4d741278bff54c02b3550e6e309d5df53c7765b8356feca703a957ad3498aa47'
CALLERS = {'16ac7c': '16ac81', '16b013': '16b018', '16b7ba': '16b7bf'}


def install(canonical, prepared):
    name = 'run_' + ENTRY
    original, current = (function(text, name) for text in (canonical, prepared))
    if digest(original) != BODY_PIN or current != original or INCLUDE in prepared:
        raise ValueError('MapPack11 SegmentCollision sphere query changed')
    sites = re.findall(r's\.services\.instruction\((0x[0-9a-f]+u)\)', original)
    if len(sites) != 76 or len(set(sites)) != 76:
        raise ValueError('MapPack11 SegmentCollision sphere query sites changed')
    for source in (canonical, prepared):
        dispatch = function(source, 'dispatch')
        public = function(source, OWNER)
        if (source.count('SourcePhysicsContactImage::MapPack11},animation(owners)') != 1 or
                dispatch.count(f'if(target==0x{ENTRY}u){{{name}(s);return;}}') != 1 or
                public.count(f'case 0x{ENTRY}u:{name}(s);break;') != 1 or
                source.count(f'{name}(s)') != len(CALLERS) + 2 or
                any(source.count(f's.push(0x{site}u,0x{return_pc}u);{name}(s);') != 1
                    for site, return_pc in CALLERS.items())):
            raise ValueError('MapPack11 SegmentCollision sphere query dispatch changed')
    opening = current.split('\n', 1)[0]
    replacement = (
        f'{opening}\n'
        '    namespace sphere = halo2::native_tu15_observed_segment_sphere;\n'
        '    sphere::test<sphere::map_pack_entry, false>(s);\n'
        '}')
    return INCLUDE + prepared.replace(current, replacement, 1), {
        ENTRY: dict(owner=OWNER, original_body_sha256=BODY_PIN,
                    observation_sites=len(sites), reference_body_retained=False,
                    image='mappack11', internal_callers=CALLERS)
    }
