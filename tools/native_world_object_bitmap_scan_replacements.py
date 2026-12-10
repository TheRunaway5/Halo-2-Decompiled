"""Bind the selected TU1.5 World 230F60 object bitmap ingress and scan."""

import re

from native_model_marker_lookup_replacements import digest, function


ENTRY = '230f60'
OWNER = '22c660'
CANONICAL = '7ad59a52084455dd581ac9ddce2500a3707bb63cd8e2f1785e704f488c702b07'
ORIGINAL = 'c02c1a75c550af15dfcc9d5c7714546041e671a5d64697f4874123bc5f67e99b'
PREPARED = '0d1daa12532b1a7d66177db7e52cd09a4325d319b089eb15de998e5bae0ed8e4'
INCLUDE = '#include "physics/runtime/native_tu15_world_object_bitmap_scan.hpp"\n'
DETAIL = 'halo2::native_world_object_bitmap_scan'
REPEAT = 'L22c674'
UNWIND = 'L22c69c'
NEXT = 'L_native_world_object_bitmap_row'
AFTER = 'if(s.services.instruction){s.services.instruction(world_observation_pc(0x22c6a7u,0x230fa7u,s));}'
SPAN = re.compile(r'^static void run_22c660\(ObservedWorldState &s\) \{\n(?P<phase>[\s\S]*?)'
                  rf'(?=^(?:{NEXT}:|{re.escape(AFTER)}))', re.M)
SITES = re.compile(r'instruction\(world_observation_pc\(0x([0-9a-f]+)u,0x([0-9a-f]+)u,s\)\)')


def authenticate(canonical):
    owner = function(canonical, 'run_' + OWNER)
    source = SPAN.search(owner)
    if (digest(owner) != CANONICAL or not source or digest(source['phase']) != ORIGINAL or
            canonical.count('case 0x22c660u:return 0x230f60u;') != 1 or
            canonical.count('case 0x22c660u:run_22c660(s);break;') != 1 or
            canonical.count('if(target==selected(0x22c660u,s.image)){run_22c660(s);return;}') != 1):
        raise ValueError('Canonical World object bitmap scan or its actual route changed')
    sites = SITES.findall(source['phase'])
    if len(sites) != 29 or any(int(actual,16)-int(disc,16)!=0x4900 for disc,actual in sites):
        raise ValueError('Canonical World object bitmap observation PCs changed')
    return source['phase']


def prepared(reference):
    for disc, actual in (('0x4514c4u','0x455dc4u'),('0x4f01f4u','0x4f54f4u')):
        marker = f'selected({disc},s.image)'
        if reference.count(marker) != 1:
            raise ValueError('Canonical World object bitmap operand changed')
        reference = reference.replace(marker, f'(s.image==SourcePhysicsContactImage::MapPack11?{disc}:{actual})', 1)
    return reference


def prefix(begin):
    return (f'    if ({DETAIL}::enabled(s)) {{\n'
            f'        if ({DETAIL}::find_next<{begin}>(s)) goto {NEXT};\n'
            f'        {DETAIL}::finish(s);\n'
            '        return;\n'
            '    }\n')


def bound_stage(reference):
    if (digest(reference) != PREPARED or
            any(reference.count(f'{label}: ') != 1 for label in (REPEAT,UNWIND))):
        raise ValueError('Prepared World object bitmap scan changed')
    unwind = (f'{UNWIND}:\n'
              f'    if ({DETAIL}::enabled(s)) {{\n'
              f'        {DETAIL}::finish(s);\n'
              '        return;\n'
              '    }\n')
    reference = reference.replace(f'{REPEAT}: ', f'{REPEAT}:\n' + prefix('false'), 1)
    reference = reference.replace(f'{UNWIND}: ', unwind, 1)
    return prefix('true') + reference


def install(canonical, output):
    reference = prepared(authenticate(canonical))
    bound = bound_stage(reference)
    owner = function(output, 'run_' + OWNER)
    current = SPAN.search(owner)
    if (not current or output.count(owner) != 1 or
            output.count('if(target==(s.image==SourcePhysicsContactImage::MapPack11?0x22c660u:0x230f60u)){run_22c660(s);return;}') != 1 or
            output.count('case 0x22c660u:run_22c660(s);break;') != 1):
        raise ValueError('Prepared World object bitmap scan lost its selected route')
    if current['phase'] == bound and output.count(INCLUDE) == 1 and owner.count(f'\n{NEXT}:') == 1:
        return output, [ENTRY]
    if current['phase'] != reference or INCLUDE in output or owner.count(AFTER) != 1:
        raise ValueError('Prepared World object bitmap scan or next row changed')
    new_owner = owner[:current.start('phase')] + bound + f'{NEXT}:\n' + owner[current.end('phase'):]
    return INCLUDE + output.replace(owner, new_owner, 1), [ENTRY]
