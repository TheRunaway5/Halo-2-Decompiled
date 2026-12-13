#!/usr/bin/env python3
"""Verify the configured MapPack11 sphere binding with both unchanged i386 images."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys

from build_launcher_engine import freeze_source, source_hashes
from collect_native_production_closure import prepare_peer_source
from generate_physics_live_support_tu15 import complete_body
from instrument_native_execution import instrument, production_preparations, replay_preparation
from native_mappack_segment_sphere_replacements import ENTRY, OWNER
from native_model_marker_lookup_replacements import function
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_crt_bounded_bytes_production import bodies, compile_input
from validate_native_object_heap_pressure import DRIVER
from validate_native_segment_sphere_tu15 import corpus
from validate_native_stack_probe_observed_tu15 import compare, run
from validate_native_tu15_crt_divide import PROFILES, RETURN, fixture


PROVIDER = 'physics/collision/source_segment_collision_generated.cpp'
IMAGE_BYTES = '8eb4f2753161280633e06a3b531e453b8392684ee80dcb5d29ed115dee116572'
IMAGE_ENTRY = {'mappack11':0x11fd00, 'tu15':0x120fa0}


def configure(scratch, source, peer_seed, mode, report_dir):
    scratch.mkdir()
    peer, dependencies = prepare_peer_source(peer_seed,scratch)
    build = scratch/'build'
    command = [sys.executable, '-B', source/'tools/run_tests.py', '--build-worker', '--build-only',
               '--source', source, '--output', report_dir/f'cmake-{mode}', '--target', 'help',
               '--cmake-arg=-G', '--cmake-arg=Ninja', '--cmake-arg=-DCMAKE_EXPORT_COMPILE_COMMANDS=ON',
               '--cmake-arg=-DHALO2_STAGE_CUSTOM_ASSETS=OFF', '--cmake-arg=-DFETCHCONTENT_FULLY_DISCONNECTED=ON',
               f'--cmake-arg=-DFETCHCONTENT_SOURCE_DIR_HALO2_DATACHANNEL={peer}',
               '--cmake-arg=-DHALO2_SPECIALIZE_NATIVE_OPERANDS=' + ('ON' if mode == 'selected' else 'OFF')]
    subprocess.run(command, check=True, stdout=subprocess.DEVNULL, timeout=240, cwd=source,
                   env={**os.environ, 'HALO2_TEST_SCRATCH': str(scratch)})
    target = 'native-operands/'+PROVIDER
    ninja = (build/'build.ninja').read_text().splitlines()
    first, = [i for i,line in enumerate(ninja) if line.startswith(f'build {target} ') and ': CUSTOM_COMMAND ' in line]
    tokens = shlex.split(next(line.split(' = ',1)[1] for line in ninja[first+1:] if line.startswith('  COMMAND = ')))
    assert Path(tokens[1]) == build and tokens[2] == '&&'
    run(tokens[3:],timeout=360)
    alias = build/target
    prepared = alias.read_text()
    canonical = (source/'src'/PROVIDER).read_text()
    (script, flags), = production_preparations('src/'+PROVIDER)
    verified, regenerated = replay_preparation(canonical,'src/'+PROVIDER,script,flags)
    assert prepared == verified and regenerated['specialized_sha256'] == sha256(alias.read_bytes()).hexdigest()
    original = bodies(canonical)
    remaining = bodies(prepared)
    assert original-remaining == {ENTRY} and not remaining-original
    _, accounting = instrument(prepared,canonical,'src/'+PROVIDER)
    owner, = [row for row in accounting['functions'] if row['symbol'] == ENTRY]
    assert owner['literal_sites'] == 0 and not owner['dynamic_instruction_forwarders']
    receipt, = regenerated['native_mappack_segment_sphere_entries'].values()
    assert receipt['observation_sites'] == 76 and not receipt['reference_body_retained']
    configured = next(row for row in json.loads((build/'compile_commands.json').read_text()) if Path(row['file'])==alias)
    syntax = compile_input(configured,build,None)
    return alias, dict(alias_sha256=sha256(alias.read_bytes()).hexdigest(),transformed_before=len(original),
                       transformed_after=len(remaining),owner=owner,preparation=tokens[3:],compiler=syntax,
                       dependencies=dependencies)


def link(exe, source, alias, sanitized):
    text = alias.read_text()
    scope = exe.with_suffix('.cpp')
    public = function(text,OWNER)
    public = re.sub(r'^case 0x([0-9a-f]+)u:run_([0-9a-f]+)\(s\);break;$',
                    lambda match: match[0] if match[1] == ENTRY else '',public,flags=re.M)
    scope.write_text(text[:text.index('long double original_trigonometric(')] + function(text,'run_'+ENTRY) +
                     '\nusing AnimationSelectionState=State;\n}\n' + public + '\n}\n')
    provider = source/'src/physics/collision/source_segment_collision.cpp'
    # Preserve the public wrapper's actual link and strip unrelated helpers by
    # section GC. Its unexercised external owners receive explicit test traps.
    traps = exe.with_name(exe.name+'-external.cpp')
    trap_names = ('source_run_unit_animation_selection_1_1','source_run_physics_world_runtime')
    trap_inputs = ('const SourceUnitAnimationRuntimeServices &services',
                   'const SourcePhysicsWorldRuntimeServices &services')
    declarations = '\n'.join(
        f'void {name}(SourcePhysicsContactMemory &, std::uint32_t, '
        + ('SourceUnitAnimationRuntimeAbi &, ' if index==0 else 'SourcePhysicsContactRuntimeAbi &, SourcePhysicsContactImage, ')
        + f'SourcePhysicsFactoryFloatingPoint, {arguments}, const SourcePhysicsContactRecordObserver &) '
        '{ throw std::runtime_error("Fixture reached an unrelated retained owner"); }'
        for index,(name,arguments) in enumerate(zip(trap_names,trap_inputs,strict=True)))
    traps.write_text('#include "halo2/source_segment_collision.hpp"\n#include "halo2/physics_world_runtime.hpp"\n'
                     '#include <stdexcept>\nnamespace halo2 {\n'+declarations+'\n}\n')
    command = ['clang++' if sanitized else 'g++', '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off',
               '-frounding-math', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
               '-I'+str(source/'src'), '-I'+str(source/'include'), '-I'+str(source/'tests'),
               '-DHALO2_TEST_MAPPACK_SEGMENT_SPHERE', source/DRIVER, scope, provider, traps, '-o', exe]
    if sanitized:
        command.extend(('-fsanitize=address,undefined','-fno-omit-frame-pointer','-fno-sanitize-recover=all'))
    run(command,timeout=240)
    return dict(compiler=command[0],scope_sha256=sha256(scope.read_bytes()).hexdigest(),
                wrapper_sha256=sha256(provider.read_bytes()).hexdigest(),sanitizer=sanitized)


def cases(entry):
    output = []
    for row in corpus(False):
        n = len(output)
        gp = row['gp']
        # Retain the exact original alias inputs while keeping only the live
        # point/stack spans from the much larger reference fixture banks.
        stack = gp[4]
        selected = sorted([(stack-32,stack+12),*((p,p+12) for p in gp[:3])])
        merged = []
        for start,end in selected:
            if merged and start <= merged[-1][1]:
                merged[-1] = merged[-1][0],max(merged[-1][1],end)
            else:
                merged.append((start,end))
        banks = {bank['address']:bytes.fromhex(bank['before']) for bank in row['banks']}
        payload = []
        for start,end in merged:
            base, = [p for p,b in banks.items() if p <= start and end <= p+len(b)]
            payload.append(dict(address=start,hex=banks[base][start-base:end-base].hex()))
        item = fixture(n,entry,0,0)
        abi = item['entry_abi']
        cw,sw,mxcsr = row['before_fp']
        # The reusable bridge accepts valid contiguous x87 occupancy. Retain
        # representative nonempty stacks without inventing physical tag words.
        abi.update(gp=gp,eflags=row['eflags'],mxcsr=mxcsr,x87_control_word=cw)
        item.update(initial_banks=payload,canonical_entry=entry)
        output.append(item)
    return output


def prove_image(label, scratch, executables):
    scratch.mkdir()
    image_path,pin,*_ = PROFILES[label]
    assert sha256(image_path.read_bytes()).hexdigest()==pin
    image = Xbe(image_path)
    entry = IMAGE_ENTRY[label]
    assert sha256(image.read(entry,0x10f)).hexdigest()==IMAGE_BYTES
    code = _Code(image,'.text')
    sites = set(complete_body(code,entry).code)
    assert len(sites)==76

    def hardware(rows, name):
        return execute(dict(image='1.5' if label=='tu15' else '1.1',cases=rows),
                       dict(entries={f'{entry:x}':entry},address_map={},
                            instruction_map={f'{pc:x}':pc for pc in sites}),scratch/name)['cases']

    normal = cases(entry)
    completed = hardware(normal,'returns')
    prefixes, seen = [], set()
    for row,actual in zip(normal,completed,strict=True):
        for site in actual['instructions']:
            if site not in seen:
                seen.add(site)
                prefixes.append(dict(row,id=1000+len(prefixes),exit_entry=site))
    assert seen==sites,[hex(site) for site in sorted(sites-seen)]
    interrupted = hardware(prefixes,'prefixes')
    requests, expected = normal+prefixes,completed+interrupted
    undefined_af = {site+code.at(site).size for site in sites if code.at(site).mnemonic=='xor'}
    for row,oracle in zip(prefixes,interrupted,strict=True):
        terminal = row['exit_entry']
        ins = code.at(terminal)
        if ins.mnemonic == 'mov' and ins.op_str.startswith('dword ptr [esp'):
            offset = ins.operands[0].mem.disp
            if terminal-entry in (0x65,0x76,0x8b):
                requests.append(dict(row,blocked_write=oracle['exit']['gp'][4]+offset))
                expected.append(oracle)
        if terminal-entry in (0,5,0x5d,0x69):
            register = {0:1,5:0,0x5d:2,0x69:4}[terminal-entry]
            address = oracle['exit']['gp'][register]+ins.operands[1].mem.disp
            requests.append(dict(row,blocked_read=address))
            expected.append(oracle)
    # At each store a post-store observer can interrupt the exact published
    # frame. The hardware packet at the next original PC has that state.
    observer_rows = []
    for row,oracle in zip(prefixes,interrupted,strict=True):
        writes = oracle['writes']
        if not writes:
            continue
        site = writes[-1]['instruction']
        if site+code.at(site).size==row['exit_entry'] and site-entry in (0x65,0x76,0x8b):
            observer_rows.append(dict(row,stop_after_store=site))
            expected.append(oracle)
    requests.extend(observer_rows)
    requests.extend(dict(row,mode='quiet') for row in normal)
    expected.extend(completed)
    report = {}
    for mode,exe in executables.items():
        batch=scratch/(mode+'.json')
        batch.write_text(json.dumps(requests,separators=(',',':')))
        _, _, provider=mode.partition('-')
        results=json.loads(run([exe,label,provider or 'segment',batch]))
        for item,result,oracle in zip(requests,results,expected,strict=True):
            diagnostic=(label,mode,item['id'],item.get('mode'),hex(item['exit_entry']))
            if item['exit_entry'] in undefined_af:
                result['eflags'] &= ~0x10
                oracle=dict(oracle,exit={**oracle['exit'],'eflags':oracle['exit']['eflags']&~0x10})
            quiet=item.get('mode')=='quiet'
            compare(result,oracle,'no-store-observer' if quiet else 'full',diagnostic)
            callback_order = list(oracle['instructions'])
            if 'blocked_read' in item or 'blocked_write' in item:
                callback_order.append(item['exit_entry'])
            expected_pc=(item['stop_after_store'] if 'stop_after_store' in item else
                         callback_order[-1] if item['exit_entry']==RETURN else item['exit_entry'])
            if not quiet:
                assert result['instructions']==callback_order,diagnostic
                assert result['position']==expected_pc,diagnostic
        report[mode]=len(results)
    return dict(image_sha256=pin,entry=hex(entry),original_sites=len(sites),returns=len(normal),
                instruction_prefixes=len(prefixes),read_failures=sum('blocked_read' in r for r in requests),
                write_failures=sum('blocked_write' in r for r in requests),
                after_store_interruptions=len(observer_rows),comparisons=report)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    root=Path.cwd()
    source=scratch/'source'
    output=args.report.resolve()
    output.parent.mkdir(parents=True,exist_ok=True)
    report=dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[])
    try:
        pins=freeze_source(root,source)
        seed=root/'build-perf-4k60/_seed/halo2_datachannel-src'
        executables,report['configured'],report['links']={},{},{}
        with ThreadPoolExecutor(2) as threads:
            preparation={mode:threads.submit(configure,scratch/mode,source,seed,mode,output.parent)
                         for mode in ('raw','selected')}
            for mode,job in preparation.items():
                alias,report['configured'][mode]=job.result()
                executables[mode]=scratch/f'linked-{mode}'
                report['links'][mode]=link(executables[mode],source,alias,mode=='selected')
            physical={image:threads.submit(prove_image,image,scratch/image,executables) for image in PROFILES}
            report['physical']={image:job.result() for image,job in physical.items()}
        assert source_hashes(source)==pins
        report.update(passed=True,source_frozen_verified=True,removed_production_bodies=1,removed_literal_sites=76,
                      original_common_bytes_sha256=IMAGE_BYTES)
    except BaseException as error:
        report['error']=repr(error)
        raise
    finally:
        output.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
