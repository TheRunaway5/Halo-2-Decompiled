"""Bind World 230FA7 object row and point setup through the real table dispatch."""

import re

import native_world_object_bitmap_scan_replacements as bitmap
from native_model_marker_lookup_replacements import digest, function


ENTRY = '230fa7'
OWNER = bitmap.OWNER
ORIGINAL = 'c48af0a392fff01a6a25d57363130c7e87bdc28003ea5ac477e4fc6249c90298'
PREPARED = '3bfa3f7d1d60a943392326642fb9514a91f30c535e5442291b112c4c991cef4c'
INCLUDE = '#include "physics/runtime/native_tu15_world_object_row_vector.hpp"\n'
DETAIL = 'halo2::native_world_object_row_vector'
START = bitmap.AFTER
NEXT = 'L_native_world_object_bitmap_distance'
AFTER = 'if(s.services.instruction){s.services.instruction(world_observation_pc(0x22c704u,0x231004u,s));}'
BOUNDARY = re.compile(rf'(?P<phase>{re.escape(START)}[\s\S]*?)(?=^(?:{NEXT}:|{re.escape(AFTER)}))', re.M)


def authenticate(canonical):
    bitmap.authenticate(canonical)
    owner = function(canonical, 'run_' + OWNER)
    source = BOUNDARY.search(owner)
    if not source or digest(source['phase']) != ORIGINAL or owner.count(AFTER) != 1:
        raise ValueError('Canonical World object row and vector setup changed')
    sites = bitmap.SITES.findall(source['phase'])
    if len(sites) != 24 or any(int(actual,16)-int(disc,16)!=0x4900 for disc,actual in sites):
        raise ValueError('Canonical World object row observation PCs changed')
    return source['phase']


def prepared(reference):
    for disc, actual in (('0x46fb64u','0x474c24u'),('0x4f11a4u','0x4f64a4u')):
        original = f'selected({disc},s.image)'
        if reference.count(original) != 1:
            raise ValueError('Canonical World object row operand changed')
        reference = reference.replace(original,f'(s.image==SourcePhysicsContactImage::MapPack11?{disc}:{actual})',1)
    if digest(reference) != PREPARED:
        raise ValueError('Prepared World object row and vector setup changed')
    return reference


def bound_stage(reference):
    return (
        f'    if ({DETAIL}::enabled(s)) {{\n'
        f'        switch ({DETAIL}::run(s)) {{\n'
        f'        case {DETAIL}::Next::Unwind: goto {bitmap.UNWIND};\n'
        f'        case {DETAIL}::Next::Scan: goto {bitmap.REPEAT};\n'
        f'        case {DETAIL}::Next::Distance: goto {NEXT};\n'
        '        }\n'
        '    }\n'
        + reference
    )


def install(canonical, output):
    reference = prepared(authenticate(canonical))
    bound = bound_stage(reference)
    owner = function(output,'run_' + OWNER)
    current = BOUNDARY.search(owner)
    if (not current or output.count(owner) != 1 or owner.count(f'\n{bitmap.NEXT}:\n') != 1 or
            bitmap.install(canonical,output)[0] != output):
        raise ValueError('Prepared World object row lost the qualified bitmap ingress')
    phase_start = owner.index(f'\n{bitmap.NEXT}:\n')+len(f'\n{bitmap.NEXT}:\n')
    if owner[phase_start:current.end('phase')] == bound and output.count(INCLUDE) == 1 and owner.count(f'\n{NEXT}:') == 1:
        return output,[ENTRY]
    if owner[phase_start:current.end('phase')] != reference or INCLUDE in output or owner.count(AFTER) != 1:
        raise ValueError('Prepared World object row or next distance dispatch changed')
    new_owner = owner[:phase_start]+bound+f'{NEXT}:\n'+owner[current.end('phase'):]
    return INCLUDE+output.replace(owner,new_owner,1),[ENTRY]
