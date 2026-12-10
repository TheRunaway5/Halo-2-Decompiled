"""Bind the final World 231004 table read, distance comparison and scan reentry."""

import re

import native_world_object_row_vector_replacements as row
from native_model_marker_lookup_replacements import digest, function


ENTRY = '231004'
OWNER = row.OWNER
ORIGINAL = '0c4a95229ea3d761dbd39a78e32da6a36a6490e3fdea803fe648b71413c271fa'
PREPARED = 'cb91b782d608186915651ab5341fa7fcaa52040a1c798a25b6d0f249ed76c4d6'
INCLUDE = '#include "physics/runtime/native_tu15_world_object_distance.hpp"\n'
DETAIL = 'halo2::native_world_object_distance'
START = row.AFTER
END = 'throw std::runtime_error("Original solver fell outside authenticated CFG");'
BOUNDARY = re.compile(rf'(?P<phase>{re.escape(START)}[\s\S]*?)(?=\n{re.escape(END)})')
GUARD = 'Required original solver dispatch target unavailable'
BRANCH = 'case 0x23100bu:return 0x22c70bu;'


def authenticate(canonical):
    row.authenticate(canonical)
    owner = function(canonical,'run_' + OWNER)
    mapper = function(canonical,'canonical_branch')
    source = BOUNDARY.search(owner)
    if (not source or digest(source['phase']) != ORIGINAL or mapper.count(BRANCH) != 1 or
            mapper.count('return 0x22c70bu;') != 1 or owner.count(START) != 1 or owner.count(END) != 1):
        raise ValueError('Canonical World distance dispatch or selected target changed')
    sites = row.bitmap.SITES.findall(source['phase'])
    if len(sites) != 12 or any(int(actual,16)-int(disc,16)!=0x4900 for disc,actual in sites):
        raise ValueError('Canonical World distance observation PCs changed')
    return source['phase']


def prepared(reference):
    original = 'selected(0x22c738u,s.image)'
    if reference.count(original) != 1:
        raise ValueError('Canonical World distance table operand changed')
    reference = reference.replace(original,'(s.image==SourcePhysicsContactImage::MapPack11?0x22c738u:0x231038u)',1)
    if digest(reference) != PREPARED:
        raise ValueError('Prepared World distance table or branch changed')
    return reference


def bound_stage(reference):
    return (
        f'    if ({DETAIL}::enabled(s)) {{\n'
        f'        {DETAIL}::run(s, [&s](std::uint32_t target) {{\n'
        '            if (canonical_branch(target,s.image) != 0x22c70bu)\n'
        f'                throw std::runtime_error("{GUARD}");\n'
        '        });\n'
        f'        goto {row.bitmap.REPEAT};\n'
        '    }\n'
        + reference
    )


def install(canonical, output):
    reference = prepared(authenticate(canonical))
    bound = bound_stage(reference)
    owner = function(output,'run_' + OWNER)
    mapper = function(output,'canonical_branch')
    current = BOUNDARY.search(owner)
    label = f'\n{row.NEXT}:\n'
    if (not current or output.count(owner) != 1 or owner.count(label) != 1 or owner.count(END) != 1 or
            mapper != function(canonical,'canonical_branch') or row.install(canonical,output)[0] != output):
        raise ValueError('Prepared World distance lost its original mapper or row ingress')
    start = owner.index(label)+len(label)
    if owner[start:current.end('phase')] == bound and output.count(INCLUDE) == 1:
        return output,[ENTRY]
    if owner[start:current.end('phase')] != reference or INCLUDE in output:
        raise ValueError('Prepared World distance stage changed')
    new_owner = owner[:start]+bound+owner[current.end('phase'):]
    return INCLUDE+output.replace(owner,new_owner,1),[ENTRY]
