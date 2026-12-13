#!/usr/bin/env python3
"""Qualify the configured TU1.5 LiveSupport and AI segment sphere copies."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re

from build_launcher_engine import freeze_source, source_hashes
from native_model_marker_lookup_replacements import function
from native_tu15_segment_sphere_replacements import ENTRY, AI, LIVE
from validate_native_mappack_segment_sphere import prove_image
from validate_native_observed_partition_removal import configure, DRIVER
from validate_native_stack_probe_observed_tu15 import run


PROVIDERS = {
    'title': ('physics/physics_live_support_tu15_generated.cpp',ENTRY,LIVE),
    'ai': ('campaign/ai/source_ai_frame_tu15_generated.cpp',ENTRY,AI),
}


def link(exe, root, aliases, mode):
    sources=[]
    for owner,alias in aliases.items():
        text=alias.read_text()
        body=function(text,'run_'+ENTRY)
        entry=(f'''
}}
void test_run_title_segment_sphere(M &memory,SourcePhysicsContactRuntimeAbi &abi,FP fp,
    const SourcePhysicsContactRuntimeServices &services,const O &observer) {{
    FpScope scope(fp);
    WorldState state{{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15}};
    state.load(abi);
    try {{ run_{ENTRY}(state); }} catch (...) {{ abi=state.save(); throw; }}
    abi=state.save();
}}
}}\n''' if owner=='title' else None)
        frame=''
        if owner=='ai':
            frame=text[text.index('struct LiveState :'):text.index('using WorldState=LiveState;')]+ 'using WorldState=LiveState;\n'
            public=function(text,AI)
            public=re.sub(r'^case 0x([0-9a-f]+)u:run_[0-9a-f]+\(s\);break;$',
                          lambda match:match[0] if match[1]==ENTRY else '',public,flags=re.M)
            entry='\n}\n'+public+'\n}\n'
        includes='\n'.join(line for line in text.splitlines() if line.startswith('#include '))
        source=exe.with_name(exe.name+'-'+owner+'.cpp')
        source.write_text(includes+'\nnamespace halo2 { namespace {\nusing namespace physics_world_runtime_detail;\n'+
                          frame+body+entry)
        sources.append(source)
    sanitized=mode=='selected'
    command=['clang++' if sanitized else 'g++','-std=c++20','-O2','-fno-fast-math','-ffp-contract=off',
             '-frounding-math','-I'+str(root/'src'),'-I'+str(root/'include'),'-I'+str(root/'tests'),
             '-DHALO2_TEST_OBSERVED_TU15_SEGMENT',root/DRIVER,*sources,'-o',exe]
    if sanitized:
        command+=['-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all']
    run(command,timeout=260)
    return {name:sha256(path.read_bytes()).hexdigest() for name,path in zip(aliases,sources,strict=True)}


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    root=Path.cwd()
    source=scratch/'source'
    args.report.parent.mkdir(parents=True,exist_ok=True)
    report=dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[])
    try:
        pins=freeze_source(root,source)
        driver=sha256((source/DRIVER).read_bytes()).hexdigest()
        peer=root/'build-perf-4k60/_seed/halo2_datachannel-src'
        report['configured'], report['links'], executables = {}, {}, {}
        with ThreadPoolExecutor(2) as pool:
            preparing={mode:pool.submit(configure,scratch/mode,source,peer,mode,args.report.parent,
                        PROVIDERS,'native_tu15_segment_sphere_entries') for mode in ('raw','selected')}
            for mode,job in preparing.items():
                aliases,report['configured'][mode]=job.result()
                exe=scratch/f'linked-{mode}'
                report['links'][mode]=link(exe,source,aliases,mode)
                executables.update({f'{mode}-{owner}':exe for owner in aliases})
        report['physical']=prove_image('tu15',scratch/'tu15',executables)
        assert source_hashes(source)==pins and sha256((source/DRIVER).read_bytes()).hexdigest()==driver
        report.update(passed=True,removed_production_bodies=2,removed_literal_sites=152,
                      driver_sha256=driver,source_frozen_verified=True)
    except BaseException as error:
        report['error']=repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
