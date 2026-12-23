"""Bind the TU1.5 World 281890 property scans and contact material owner."""

import re

from native_model_marker_lookup_replacements import digest, function


ENTRY = '281890'
OWNER = '27de20'
ORIGINAL = '4167dad050ba82c2ce2cd128aacf41ce4e4494e9e58d75d442dc37415a60fa6d'
SELECTOR = '20de37b96fc56e19b3ec67f5a2e7aedebe84b001436654380330b4704430f0f2'
PREPARED = '031e8fb0ffbafa1c2bc2144a94523114adaf0270d0e11db02bf021425d5ed76e'
MAIN = 'cf331ff1158277879d092eea2c3fff6af82f5ef58e47701bf116d8f00c968525'
HITS = '9bb5432925b319a814fb9bef45c23d8042a75d9ea7fd1fd165265f14aa78e0b4'
INCLUDE = '#include "physics/runtime/native_tu15_world_shape_properties.hpp"\n'
DETAIL = 'halo2::native_world_shape_properties'
HEADER = 'static void run_27de20(ObservedWorldState &s) {\n'
NEXT = 'L27dec9'
HOOK = (f'    if ({DETAIL}::enabled(s))\n'
        f'        return {DETAIL}::run(s, {DETAIL}::Children<ObservedWorldState>{{\n'
        '            run_27e160, dispatch, run_1c8f10, run_1d3df0, run_1d2cf0, run_1d2f10,\n'
        '            run_208fb0, run_1d8e50, run_2297d0, run_22c660, run_1d8ef0, run_2285a0, run_209040});\n')
SITES = re.compile(r'\.instruction\(world_observation_pc\(0x([0-9a-f]+)u,0x([0-9a-f]+)u,s\)\)')


def scans(body):
    if (not body.startswith(HEADER) or body.count(f'\n{NEXT}:') != 1 or
            body.count('\nL27e100:') != 1 or body.count('\nL27e130:') != 1):
        raise ValueError('World shape property scan labels changed')
    main = body[len(HEADER):body.index(f'{NEXT}:')]
    hits = body[body.index('L27e100:'):body.index('L27e130:')]
    if digest(main) != MAIN or digest(hits) != HITS:
        raise ValueError('World shape property scan or hit instructions changed')
    parts = [SITES.findall(main),SITES.findall(hits)]
    if ([len(part) for part in parts] != [59,11] or
            any(int(actual,16)-int(disc,16)!=0x3a70 for part in parts for disc,actual in part)):
        raise ValueError('World shape property observation PCs changed')
    return parts


def authenticate(canonical):
    owner = function(canonical,'run_' + OWNER)
    route = re.search(r'^std::uint32_t selected\([^\n]+', canonical, re.M)
    if (not route or digest(route[0]) != SELECTOR or digest(owner) != ORIGINAL or
            canonical.count('case 0x27de20u:return 0x281890u;') != 1 or
            canonical.count('case 0x27de20u:run_27de20(s);break;') != 1 or
            canonical.count('if(target==selected(0x27de20u,s.image)){run_27de20(s);return;}') != 1 or
            canonical.count('run_27de20(s);') != 4):
        raise ValueError('Canonical World shape property owner or incoming routes changed')
    return scans(owner)


def install(canonical, output):
    authenticate(canonical)
    owner = function(output,'run_' + OWNER)
    if (output.count(owner) != 1 or output.count('case 0x27de20u:run_27de20(s);break;') != 1 or
            output.count('if(target==(s.image==SourcePhysicsContactImage::MapPack11?0x27de20u:0x281890u))'
                         '{run_27de20(s);return;}') != 1 or output.count('run_27de20(s);') != 4):
        raise ValueError('Prepared World shape property owner lost its World routes')
    if owner.startswith(HEADER+HOOK) and output.count(INCLUDE) == 1:
        if digest(owner.replace(HEADER+HOOK,HEADER,1)) != PREPARED:
            raise ValueError('Prepared World shape property native owner changed')
        return output,[ENTRY]
    if digest(owner) != PREPARED or INCLUDE in output:
        raise ValueError('Prepared World shape property reference changed')
    scans(owner)
    return INCLUDE+output.replace(owner,owner.replace(HEADER,HEADER+HOOK,1),1),[ENTRY]
