#!/usr/bin/env python3
"""Verify configured AI, effect, and dual-image pool datum deletion copies."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import sys

from build_launcher_engine import freeze_source, source_hashes
from native_model_marker_lookup_replacements import function
from validate_native_observed_partition_removal import DRIVER, configure, verify
from validate_native_stack_probe_observed_tu15 import run


PROVIDERS = {
    'ai': ('campaign/ai/source_ai_frame_tu15_generated.cpp','16e8a0','source_run_ai_frame_tu15'),
    'effect': ('rendering/effects/source_effect_particle_frame_tu15_generated.cpp','16e8a0','source_run_effect_particle_frame_tu15'),
    'pool': ('physics/physics_pool_startup_runtime_generated.cpp','16d4c0','source_run_physics_pool_startup_runtime'),
}
VEHICLE = {'vehicle': ('physics/vehicles/physics_vehicle_environment_state_tu15_generated.cpp',
                       '16e8a0','source_run_physics_vehicle_environment_state_runtime')}
SWITCH_CASE = re.compile(r'^case 0x([0-9a-f]+)u:run_([0-9a-f]+)\(s\);break;$',re.M)


def link(exe, source, aliases, mode):
    sources = []
    for owner, alias in aliases.items():
        text = alias.read_text()
        _, entry, export = (PROVIDERS|VEHICLE)[owner]
        includes = '\n'.join(line for line in text.splitlines() if line.startswith('#include '))
        if owner == 'vehicle':
            namespace = 'physics_vehicle_motion_math_detail'
            frame = ''
        else:
            namespace = 'physics_world_runtime_detail'
            frame = ('\n'+text[text.index('struct LiveState :'):text.index('using WorldState=LiveState;')]+
                     'using WorldState=LiveState;\n') if owner != 'pool' else ''
        body = function(text, 'run_'+entry)
        public = function(text, export)
        public = SWITCH_CASE.sub(lambda match: match[0] if match[1]==entry else '',public)
        if owner == 'vehicle':
            begin = public.index(' };\n switch(entry)')+len(' };\n')
            end = public.index(' FpScope scope(fp);')
            public = public[:begin] + ' if(entry!=0x16e8a0u)throw std::runtime_error("Unrelated vehicle datum owner");\n' + public[end:]
            public = re.sub(r'^if\(call.target==0x([0-9a-f]+)u\)\{[^\n]+\}\n',
                            lambda match: match[0] if match[1]==entry else '',public,flags=re.M)
        code = (includes+f'\nnamespace halo2 {{ namespace {{\nusing namespace {namespace};\n'+
                frame+body+'\n}\n'+public+'\n}\n')
        output = exe.with_name(exe.name+'-'+owner+'.cpp')
        output.write_text(code)
        sources.append(output)
    selected = mode=='selected'
    command = ['clang++' if selected else 'g++','-std=c++20','-O2','-fno-fast-math','-ffp-contract=off',
               '-frounding-math','-I'+str(source/'src'),'-I'+str(source/'include'),'-I'+str(source/'tests'),
               '-DHALO2_TEST_OBSERVED_VEHICLE_DATUM' if 'vehicle' in aliases else '-DHALO2_TEST_OBSERVED_DATUM_COPIES',
               source/DRIVER,*sources,'-o',exe]
    if selected:
        command += ['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer']
    run(command,timeout=200)
    return {owner:sha256(path.read_bytes()).hexdigest() for owner,path in zip(aliases,sources,strict=True)}


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--vehicle',action='store_true')
    args=parser.parse_args()
    owned=Path(os.environ['HALO2_TEST_SCRATCH'])
    source=owned/'source'
    root=Path.cwd()
    output=args.report.resolve()
    output.parent.mkdir(parents=True,exist_ok=True)
    providers = VEHICLE if args.vehicle else PROVIDERS
    images = ('tu15',) if args.vehicle else ('mappack11','tu15')
    report=dict(passed=False,owned_scratch=str(owned),retained_large_artifacts=[])
    try:
        pins=freeze_source(root,source)
        driver_pin=sha256((source/DRIVER).read_bytes()).hexdigest()
        seed=root/'build-perf-4k60/_seed/halo2_datachannel-src'
        configurations, report['configured'], report['links'] = {}, {}, {}
        with ThreadPoolExecutor(2) as pool:
            configure_modes = {mode:pool.submit(configure,owned/mode,source,seed,mode,output.parent,
                               providers,'native_observed_datum_delete_entries') for mode in ('raw','selected')}
            for mode, future in configure_modes.items():
                aliases,report['configured'][mode]=future.result()
                exe=owned/f'linked-{mode}'
                report['links'][mode]=link(exe, source, aliases, mode)
                configurations[mode]=exe
            test_modes = {image:{f'{owner}/{mode}':exe for mode,exe in configurations.items()
                                 for owner in (providers if image=='tu15' else ('pool',))}
                          for image in images}
            hardware={image:pool.submit(verify,image,owned/image,executables,datum_only=True,mappack_stores=('pool',))
                      for image,executables in test_modes.items()}
            report['physical']={image:future.result() for image,future in hardware.items()}
        assert source_hashes(source)==pins and sha256((source/DRIVER).read_bytes()).hexdigest()==driver_pin
        report.update(passed=True,source_frozen_verified=True,removed_production_bodies=len(providers),
                      removed_literal_sites=62*len(providers),driver_sha256=driver_pin,
                      scope='Configured native wrappers and scoped public owner links.' if args.vehicle else
                      'Configured wrappers and public owner switches. Pool startup preserves canonical store PCs in both images.')
    except BaseException as error:
        report['error']=repr(error)
        raise
    finally:
        output.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
