#!/usr/bin/env python3
"""Compare the configured partition unlink and real datum children to both i386 images."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shlex
import struct
import subprocess
import sys

from build_launcher_engine import freeze_source, source_hashes
from collect_native_production_closure import prepare_peer_source
from generate_physics_live_support_tu15 import complete_body
from native_model_marker_lookup_replacements import function
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code
from split_native_translation_unit import split
from validate_native_attachment_spatial_detachment_tu15 import (
    state, U, ROOTOBJ, KEY, HEAD, OUTER, OUTDATUM, OUTROWS,
)
from validate_native_crt_bounded_bytes_production import bodies, compile_input
from validate_native_object_heap_pressure import DRIVER
from validate_native_stack_probe_observed_tu15 import compare, run
from validate_native_tu15_crt_divide import PROFILES, RETURN, fixture


PROVIDERS = {
    'title': ('physics/physics_live_support_tu15_generated.cpp','1d30f0','source_run_physics_live_support_tu15'),
    'fixed': ('gameplay/units/death_object_phases_generated.cpp','1ce830','source_run_death_object_phase_bodies_1_1'),
    'datum': ('gameplay/units/unit_object_runtime_generated.cpp','16d4c0','source_run_unit_object_graph_1_1'),
}
IMAGE = {'tu15': (0x1d30f0,0x16e8a0,'22f1f90f3319ae76b7e23152e21d3f19159b86955e6ac75c68f3bd60c030af23'),
         'mappack11': (0x1ce830,0x16d4c0,'a0e15cac7065f14eb4f5b766e10d9ac7fc6434ba259f62b99926fbe255c7c6fc')}
DATUM_PIN = '23b798b8683109fa7356d9ad3286103f8a10c6b359d4913263b3565af7392996'
DISPATCH_SOURCES = tuple('src/physics/'+name for name in (
    'native_tu15_array_allocator.cpp', 'native_tu15_stack_arena.cpp',
    'native_tu15_main_heap_release.cpp', 'native_tu15_main_heap_allocate.cpp',
    'native_tu15_raw_allocator.cpp', 'native_tu15_physical_epoch.cpp',
))


def configure(owned, source, peer_seed, mode, output, providers=PROVIDERS,
              receipt_key='native_observed_partition_removal_entries', companions=None):
    owned.mkdir()
    peer, dependencies = prepare_peer_source(peer_seed,owned)
    build = owned/'build'
    command = [sys.executable, '-B', source/'tools/run_tests.py', '--build-worker', '--build-only',
               '--source', source, '--output', output/f'cmake-{mode}', '--target', 'help',
               '--cmake-arg=-G', '--cmake-arg=Ninja', '--cmake-arg=-DCMAKE_EXPORT_COMPILE_COMMANDS=ON',
               '--cmake-arg=-DHALO2_STAGE_CUSTOM_ASSETS=OFF', '--cmake-arg=-DFETCHCONTENT_FULLY_DISCONNECTED=ON',
               f'--cmake-arg=-DFETCHCONTENT_SOURCE_DIR_HALO2_DATACHANNEL={peer}',
               '--cmake-arg=-DHALO2_SPECIALIZE_NATIVE_OPERANDS='+('ON' if mode=='selected' else 'OFF')]
    subprocess.run(command, check=True, stdout=subprocess.DEVNULL, timeout=240, cwd=source,
                   env={**os.environ,'HALO2_TEST_SCRATCH':str(owned)})
    commands = {Path(row['file']):row for row in json.loads((build/'compile_commands.json').read_text())}
    ninja = (build/'build.ninja').read_text().splitlines()
    aliases, results = {}, {}
    for owner,(relative,entry,_) in providers.items():
        target = 'native-operands/'+relative
        first, = [i for i,line in enumerate(ninja) if line.startswith(f'build {target} ') and ': CUSTOM_COMMAND ' in line]
        tokens = shlex.split(next(line.split(' = ',1)[1] for line in ninja[first+1:] if line.startswith('  COMMAND = ')))
        run(tokens[3:],timeout=350)
        alias = build/target
        canonical, prepared = (source/'src'/relative).read_text(), alias.read_text()
        assert entry in bodies(canonical) and entry not in bodies(prepared)
        assert f'native_frame_misc_reference_{entry}' not in prepared
        receipts = json.loads(alias.with_suffix('.operands.json').read_text())
        key = receipt_key[owner] if isinstance(receipt_key, dict) else receipt_key
        covered = {entry:key, **(companions or {}).get(owner,{})}
        manifest = owned/f'{owner}-accounting.json'
        # Accounting authenticates every alias by replay. Use the same frozen
        # preparation policies that produced this configured compiler input.
        run([sys.executable,'-B',source/'tools/instrument_native_execution.py',
             '--source',alias,'--canonical',source/'src'/relative,'--root',source,
             '--output',owned/f'{owner}-accounted.cpp','--manifest',manifest],timeout=750)
        accounting = json.loads(manifest.read_text())
        rows={line['symbol']:line for line in accounting['functions'] if line['symbol'] in covered}
        if alias not in commands:
            shards = build/'native-translations'/alias.stem
            stem = str(shards.relative_to(build))
            command_line = next(line for line in ninja if 'COMMAND = ' in line and
                                'split_native_translation_unit.py' in line and stem in line)
            partition_options = shlex.split(command_line.split(' = ',1)[1])
            parts = int(partition_options[partition_options.index('--count')+1])
            plan = split(alias,shards,parts)
            entries = {part['entry']:shards/f"body_{part['chunk']:03d}.cpp" for part in plan['entries']}
        translated = bodies(prepared)
        details, syntax = {}, {}
        for symbol,key in covered.items():
            row=rows[symbol]
            assert symbol not in translated and not row['literal_sites'] and not row['dynamic_instruction_forwarders']
            compiled = alias if alias in commands else entries[f'run_{symbol}']
            if compiled not in syntax:
                syntax[compiled]=compile_input(commands[compiled],build,None)
            details[symbol]=dict(receipt=receipts[key][symbol],accounting=row,compiler=syntax[compiled])
        results[owner] = dict(alias_sha256=sha256(alias.read_bytes()).hexdigest(),
                              remaining_translated_bodies=len(translated),**details.pop(entry))
        if details:
            results[owner]['companions']=details
        aliases[owner] = alias
    return aliases,dict(providers=results,dependencies=dependencies)


def retain_only_dispatch(text, selected):
    dispatch = function(text,'dispatch')
    if selected:
        signature = dispatch[:dispatch.index('{')+1]
        dispatch = signature + dispatch[dispatch.index('switch(target){'):]
        dispatch = re.sub(r'case 0x[0-9a-f]+u:run_[0-9a-f]+\(s\);return;', '', dispatch)
    else:
        dispatch = re.sub(r'if\(target==0x[0-9a-f]+u\)\{run_[0-9a-f]+\(s\);return;\}', '', dispatch)
    return dispatch


def scoped_links(exe, source, aliases, sanitized):
    sources = []
    for owner,alias in aliases.items():
        _,entry,export=PROVIDERS[owner]
        text=alias.read_text()
        child=function(text,'run_'+entry)
        includes='\n'.join(line for line in text.splitlines() if line.startswith('#include '))
        if owner=='title':
            # Keep the actual post-specialization datum dispatch. The
            # original public LiveSupport switch does unrelated live-engine
            # owner publication outside this leaf, so use its admitted State.
            header = includes+'\nnamespace halo2 { namespace {\nusing namespace physics_world_runtime_detail;\n'
            tail = '''
}
void test_run_title_partition_removal(M &m,std::uint32_t entry,SourcePhysicsContactRuntimeAbi &abi,FP fp,
    const SourcePhysicsContactRuntimeServices &services,const O &observe) {
    FpScope scope(fp);
    WorldState s{m,observe,services,SourcePhysicsContactImage::TitleUpdate15};
    s.load(abi);
    try {
        if (entry == 0x16e8a0u) native_observed_datum_delete::erase<LITERAL_TAG,SourcePhysicsContactImage::TitleUpdate15>(s);
        else run_1d30f0(s);
    } catch (...) { abi=s.save(); throw; }
    abi=s.save();
}
}
'''.replace('LITERAL_TAG','true' if sanitized else 'false')
            code=header+retain_only_dispatch(text,True)+'\n'+child+tail
        else:
            header=text[:text.index('long double original_trigonometric(')]
            public=function(text,export)
            public=re.sub(r'^case 0x([0-9a-f]+)u:run_([0-9a-f]+)\(s\);break;$',
                          lambda match: match[0] if match[1]==entry else '',public,flags=re.M)
            routes=(retain_only_dispatch(text,False)+'\n') if owner=='fixed' else ''
            code=header+routes+child+'\nusing AnimationSelectionState=State;\n}\n'+public+'\n}\n'
        scoped=exe.with_name(exe.name+'-'+owner+'.cpp')
        scoped.write_text(code)
        sources.append(scoped)
    command = ['clang++' if sanitized else 'g++', '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off',
               '-frounding-math','-I'+str(source/'src'),'-I'+str(source/'include'),'-I'+str(source/'tests'),
               '-DHALO2_TEST_OBSERVED_PARTITION_REMOVAL',source/DRIVER,*sources]
    if sanitized:
        command.extend(('-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all'))
        command.extend(source/name for name in DISPATCH_SOURCES)
    command.extend(('-o',exe))
    run(command,timeout=300)
    return {name:sha256(path.read_bytes()).hexdigest() for name,path in zip(aliases,sources,strict=True)}


def corpus(remove, erase):
    cases=[]
    for length in (0,1,3):
        for topology in ('first','middle','missing','empty'):
            for first,second in ((12,24),(13,21)):
                for debug in (0,8):
                    cases.append((remove,length,topology,first,second,debug,False))
    cases.extend((erase,1,'first',12+tail,24,8,df) for tail in range(4) for df in (False,True))
    for number,(entry,length,topology,outer_stride,inner_stride,debug,df) in enumerate(cases):
        request=fixture(number,entry,0,0)
        request['canonical_entry']=entry
        banks=bytearray(0x8000)
        for address,value in state(outer_stride=outer_stride,inner_stride=inner_stride,debug=debug,
                                   length=length,kind=topology):
            struct.pack_into('<I',banks,address,value)
        gp=request['entry_abi']['gp']
        gp[7]=ROOTOBJ
        request['entry_abi']['eflags'] &= ~1024
        request['entry_abi']['eflags'] |= 1024 if df else 0
        initial=request['initial_banks'][0]
        stack=bytearray.fromhex(initial['hex'])
        struct.pack_into('<3I',stack,64,RETURN,KEY,HEAD)
        if entry==erase:
            gp[0],gp[2]=OUTDATUM,OUTER
            # Exercise a datum at the end of the current extent and the
            # previous-salt reread after the shrink store.
            struct.pack_into('<I',banks,OUTER-U+0x38,3)
            if outer_stride % 2 == 0:
                struct.pack_into('<H',banks,OUTROWS-U+outer_stride,0)
        initial['hex']=stack.hex()
        request['initial_banks'].append(dict(address=U,hex=banks.hex()))
        yield request


def verify(image, owned, executables, *, datum_only=False, mappack_stores=()):
    owned.mkdir()
    path,pin,*_ = PROFILES[image]
    assert sha256(path.read_bytes()).hexdigest()==pin
    code=_Code(Xbe(path),'.text')
    removal,datum,removal_pin=IMAGE[image]
    sites=set()
    undefined={}
    bodies = [(datum,62,DATUM_PIN)]
    if not datum_only:
        bodies.append((removal,50,removal_pin))
    for entry,count,digest in bodies:
        instructions=[code.at(pc) for pc in sorted(complete_body(code,entry).code)]
        assert len(instructions)==count and sha256(b''.join(bytes(i.bytes) for i in instructions)).hexdigest()==digest
        addresses={instruction.address for instruction in instructions}
        passthrough={'mov','lea','movsx','push','pop','not','rep stosb','rep stosd'}
        for i in instructions:
            sites.add(i.address)
            mask={'imul':0xd4,'and':0x10,'test':0x10,'sar':0x810,'shr':0x810,'shl':0x810}.get(i.mnemonic,0)
            if mask:
                cursor=i.address+i.size
                while cursor in addresses:
                    undefined[cursor]=mask
                    following=code.at(cursor)
                    if following.mnemonic not in passthrough:
                        break
                    cursor+=following.size

    def hardware(rows, name):
        return execute(dict(image='1.5' if image=='tu15' else '1.1',cases=rows),
                       dict(entries={f'{entry:x}':entry for entry,_,_ in bodies},address_map={},
                            instruction_map={f'{pc:x}':pc for pc in sites}),owned/name)['cases']

    returns=[row for row in corpus(removal,datum) if not datum_only or row['entry']==datum]
    result=hardware(returns,'returns')
    past,prefixes=set(),[]
    for row,original in zip(returns,result,strict=True):
        for pc in original['instructions']:
            if pc in past:
                continue
            past.add(pc)
            prefixes.append(dict(row,id=100+len(prefixes),exit_entry=pc))
    assert past==sites,[hex(pc) for pc in sorted(sites-past)]
    stops=hardware(prefixes,'prefixes')
    requests,expected=returns+prefixes,result+stops
    requests += [dict(row,mode='quiet') for row in returns]
    expected += result
    counts={}
    batch=owned/'requests.json'
    batch.write_text(json.dumps(requests,separators=(',',':')))
    for mode,exe in executables.items():
        provider, mode = mode.split('/',1) if '/' in mode else ('partition',mode)
        native=json.loads(run([exe,image,provider,batch],timeout=300))
        for request,actual,oracle in zip(requests,native,expected,strict=True):
            tag=image,mode,request['id'],hex(request['exit_entry'])
            ignored=undefined.get(request['exit_entry'],0)
            if ignored:
                actual['eflags'] &= ~ignored
                oracle=dict(oracle,exit={**oracle['exit'],'eflags':oracle['exit']['eflags']&~ignored})
            if provider in mappack_stores and image=='tu15':
                oracle=dict(oracle,writes=[{**store,'instruction':store['instruction']-0x13e0}
                                          for store in oracle['writes']])
            quiet=request.get('mode')=='quiet'
            compare(actual,oracle,'no-store-observer' if quiet else 'full',tag)
            if not quiet:
                assert actual['instructions']==oracle['instructions'],(tag,actual['instructions'],oracle['instructions'])
        counts[f'{provider}/{mode}' if datum_only else mode]=len(native)
    return dict(image_sha256=pin,**({} if datum_only else {'removal_sha256':removal_pin}),
                datum_sha256=DATUM_PIN,original_sites=len(sites),
                returns=len(returns),instruction_prefixes=len(prefixes),comparisons=counts)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    owned=Path(os.environ['HALO2_TEST_SCRATCH'])
    source=owned/'source'
    root=Path.cwd()
    output=args.report.resolve()
    output.parent.mkdir(parents=True,exist_ok=True)
    report=dict(passed=False,owned_scratch=str(owned),retained_large_artifacts=[])
    try:
        pins=freeze_source(root,source)
        driver_pin=sha256((source/DRIVER).read_bytes()).hexdigest()
        seed=root/'build-perf-4k60/_seed/halo2_datachannel-src'
        executables,report['configured'],report['links']={},{},{}
        with ThreadPoolExecutor(2) as pool:
            configurations={mode:pool.submit(configure,owned/mode,source,seed,mode,output.parent)
                            for mode in ('raw','selected')}
            for mode,future in configurations.items():
                aliases,report['configured'][mode]=future.result()
                exe=owned/f'linked-{mode}'
                report['links'][mode]=scoped_links(exe,source,aliases,mode=='selected')
                executables[mode]=exe
            hardware={image:pool.submit(verify,image,owned/image,executables) for image in PROFILES}
            report['physical']={image:future.result() for image,future in hardware.items()}
        assert source_hashes(source)==pins and sha256((source/DRIVER).read_bytes()).hexdigest()==driver_pin
        report.update(passed=True,source_frozen_verified=True,driver_sha256=driver_pin,
                      removed_production_bodies=3,removed_literal_sites=162)
    except BaseException as error:
        report['error']=repr(error)
        raise
    finally:
        output.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
