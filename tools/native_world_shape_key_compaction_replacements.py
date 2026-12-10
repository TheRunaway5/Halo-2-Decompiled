"""Authenticate the World copy of TU1.5 shape-key compaction at 1F6FA0."""

import re

from native_model_marker_lookup_replacements import digest, function
import native_shape_key_filter_replacements as filter_binding


ENTRY = '1f6fa0'
OWNER = '1f26b0'
CHILD = '1f2db0'
ORIGINAL = '184ad64995ba2d5fe28151bdc4a3f0e0faa9bfecf54f064114671091a11b4921'
PREPARED = 'b75af49d4cccf574f02fc521d02417548b79414cf05ef423d1026bd31f16360f'
INCLUDE = '#include "physics/runtime/native_tu15_world_shape_key_compaction.hpp"\n'
DETAIL = 'halo2::native_world_shape_key_compaction'
HEADER = f'static void run_{OWNER}(ObservedWorldState &s) {{\n'
HOOK = (f'    if ({DETAIL}::enabled(s.image)) {{ {DETAIL}::run(s,[&s] {{ run_{CHILD}(s); }}); return; }}\n')
SITES = re.compile(r'\.instruction\(world_observation_pc\(0x([0-9a-f]+)u,0x([0-9a-f]+)u,s\)\)')
PUBLIC = f'case 0x{OWNER}u:run_{OWNER}(s);break;'
DIRECT_PARENT = 'run_1f26b0(s);'
SELECTED_RETURN = 'selected(0x1f26cfu,s.image)'
PREPARED_RETURN = '(s.image==SourcePhysicsContactImage::MapPack11?0x1f26cfu:0x1f6fbfu)'


def authenticate(canonical):
    owner = function(canonical, 'run_' + OWNER)
    if (digest(owner) != ORIGINAL or not owner.startswith(HEADER)
            or owner.count(SELECTED_RETURN) != 1 or owner.count('run_1f2db0(s);') != 1
            or not filter_binding.admitted(canonical)
            or canonical.count(PUBLIC) != 1
            or canonical.count(f'if(target==selected(0x{OWNER}u,s.image)){{run_{OWNER}(s);return;}}') != 1
            or function(canonical, 'run_1f2420').count(DIRECT_PARENT) != 1):
        raise ValueError('Canonical World shape-key filter routes changed')
    mapping = filter_binding.mapping(canonical)
    if any(mapping.get(disc) != actual for disc, actual in ((0x1f26b0, 0x1f6fa0), (0x1f26cf, 0x1f6fbf))):
        raise ValueError('World shape-key filter selected address changed')
    sites = SITES.findall(owner)
    if (len(sites) != 35 or len(set(sites)) != 35
            or any(int(actual, 16) - int(disc, 16) != 0x48f0 for disc, actual in sites)):
        raise ValueError('World shape-key filter observation PCs changed')
    return owner


def reference(canonical):
    prepared = authenticate(canonical).replace(SELECTED_RETURN, PREPARED_RETURN, 1)
    if digest(prepared) != PREPARED:
        raise ValueError('Prepared World shape-key filter changed')
    return prepared


def install(canonical, output):
    prepared = reference(canonical)
    owner = function(output, 'run_' + OWNER)
    if (output.count(owner) != 1 or output.count(PUBLIC) != 1
            or output.count(f'if(target==(s.image==SourcePhysicsContactImage::MapPack11?0x{OWNER}u:0x{ENTRY}u))'
                            f'{{run_{OWNER}(s);return;}}') != 1
            or function(output, 'run_1f2420').count(DIRECT_PARENT) != 1
            or filter_binding.prefix() not in function(output, 'run_' + CHILD)):
        raise ValueError('Prepared World shape-key filter lost its public route or genuine native child')
    bound = prepared.replace(HEADER, HEADER + HOOK, 1)
    if owner == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if owner != prepared or INCLUDE in output:
        raise ValueError('Prepared World shape-key filter body changed')
    return INCLUDE + output.replace(owner, bound, 1), [ENTRY]
