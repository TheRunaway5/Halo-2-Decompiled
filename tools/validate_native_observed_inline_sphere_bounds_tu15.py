#!/usr/bin/env python3
"""Qualify the complete TU1.5 306DE0 generated observer and stack boundary."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import struct
import subprocess

from generate_physics_live_support_tu15 import complete_body
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from validate_native_bsp_surface_scan_tu15 import DRIVER
from validate_native_inline_sphere_bounds_tu15 import CHILD, CHILD_BODY, cases
from validate_native_tu15_crt_divide import ABI_KEYS, fixture as initial_abi


HEADER = Path('src/physics/runtime/native_observed_inline_sphere_bounds.hpp')
VECTOR_STORES = {0x306e49,0x306ebe,0x306ec1}


def original(scratch):
    image=Xbe(NEW_DEFAULT)
    assert sha256(image.data).hexdigest()==NEW_PIN
    code=_Code(image,'.text')
    sites=sorted(complete_body(code,CHILD).code)
    assert len(sites)==76
    assert sha256(b''.join(code.at(site).bytes for site in sites)).hexdigest()==CHILD_BODY
    paired=dict(address_map={},entries={f'{CHILD:x}':CHILD},instruction_map={f'{pc:x}':pc for pc in sites})
    requests=[]
    for row in cases(image):
        if row['entry'] != CHILD or row['alignment_fault']:
            continue
        index=len(requests)
        case=initial_abi(index,CHILD,0,0)
        gp=list(row['gp'])
        gp[4]=0x61200800 + 4*(index%8)
        cw,sw,mxcsr=row['before_fp']
        case['entry_abi'].update(gp=gp,x87_control_word=cw,x87_status=sw,mxcsr=mxcsr,x87_values=row['live_x87'])
        tag=0xffff
        for lane in range(len(row['live_x87'])):
            tag&=~(3<<((((sw>>11)+lane)&7)*2))
        case['entry_abi']['x87_tag']=tag
        payload=bytes((index*17+byte)&255 for byte in range(0xc0))
        stack=struct.pack('<4I',case['return_address'],*row['arguments'])
        case['initial_banks']=[dict(address=gp[4]-0xc0,hex=(payload+stack).hex()),
                               *(dict(address=bank['address'],hex=bank['before']) for bank in row['banks'])]
        requests.append(case)
    full=execute(dict(image='1.5',cases=requests),paired,scratch/'original')
    seen={pc for case in full['cases'] for pc in case['instructions']}
    assert seen==set(sites)
    for case in full['cases']:
        case['children']=[]
        for site in VECTOR_STORES:
            writes=[event for event in case['writes'] if event['instruction']==site]
            if writes:
                assert len(writes)%2==0
                for lo,hi in zip(writes[::2],writes[1::2],strict=True):
                    assert hi['address']==lo['address']+8
                    assert all(len(event['written'])==16 for event in (lo,hi))

    faults=[]
    for site in (0x306de0,0x306dec,0x306ded,0x306e49,0x306e55,0x306e63,0x306ea6,0x306ebe,0x306ec1):
        reference=next(case for case in full['cases'] if site in case['instructions'])
        request=requests[reference['id']]
        faults.append(dict(request,id=1000+len(faults),exit_entry=site))
    prefixes=execute(dict(image='1.5',cases=faults),paired,scratch/'original-store-prefixes')
    full['single_stepped_original_instructions']+=prefixes['single_stepped_original_instructions']
    for case in prefixes['cases']:
        g=case['exit']['gp']
        site=case['exit_entry']
        if site in (0x306de0,0x306dec,0x306ded):
            address=g[4]-4
        elif site == 0x306e49:
            address=(g[1]+g[0])&0xffffffff
        elif site in (0x306e55,0x306e63,0x306ea6):
            address=g[4]+0xc
        else:
            address=g[0]+(0x10 if site==0x306ec1 else 0)
        case.update(children=[],denied_write=address)
        case['instructions'].append(site)
    full['cases']+=prefixes['cases']
    return full,sites


def compare(scratch,result,compiler):
    source=DRIVER.read_text()
    source=source.replace('native_tu15_vehicle_component_shapes.hpp','native_observed_inline_sphere_bounds.hpp')
    source=source.replace('native_tu15_vehicle_component_shapes::run<Literal>(state, child_route);',
                          'native_observed_inline_sphere_bounds::run<Literal>(state);')
    source=source.replace(
        '    services.instruction = [&](Word site) { instructions.push_back(site); };',
        '    services.instruction = [&](Word site) {\n'
        '        instructions.push_back(site);\n'
        '        if (request.contains("denied_write") && site == request.at("exit_entry"))\n'
        '            memory.denied_write = request.at("denied_write");\n'
        '    };')
    source=source.replace('        stopped = true;\n    }',
                         '        stopped = true;\n'
                         '    } catch (const std::runtime_error &error) {\n'
                         '        if (!request.contains("denied_write") || '
                         'std::string_view(error.what()) != "Authored write rejected") throw;\n'
                         '        stopped = true;\n'
                         '    }')
    driver=scratch/'observed.cpp'
    driver.write_text(source)
    binary=scratch/f'{compiler}-observed'
    command=[compiler,'-std=c++20','-O1','-fno-fast-math','-ffp-contract=off','-frounding-math',
             '-Isrc','-Iinclude','-Itests',str(driver),'-o',str(binary)]
    subprocess.run(command,check=True,timeout=180)
    inputs=scratch/'observed.json'
    inputs.write_text(json.dumps(result['cases'],separators=(',',':')))
    readings=json.loads(subprocess.check_output([binary,inputs],timeout=140))
    for case,variants in zip(result['cases'],readings,strict=True):
        for mode,output in zip(('raw','selected'),variants,strict=True):
            label=compiler,mode,case['id']
            for key in ABI_KEYS:
                if key=='eflags':
                    assert (output[key]^case['exit'][key])&~0x10==0,(label,key,output[key],case['exit'][key])
                else:
                    assert output[key]==case['exit'][key],(label,key,output[key],case['exit'][key])
            for key in ('instructions','writes','final_banks'):
                assert output[key]==case[key],(label,key)
    return command


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    result,sites=original(scratch)
    commands=[compare(scratch,result,compiler) for compiler in ('g++','clang++')]
    report=dict(scratch=str(scratch),original_sha256=NEW_PIN,body_sha256=CHILD_BODY,
                header_sha256=sha256(HEADER.read_bytes()).hexdigest(),physically_compared_sites=len(sites),
                comparisons=len(result['cases'])*2*len(commands),
                original_store_rejection_prefixes=sum('denied_write' in c for c in result['cases']),
                original_instructions=result['single_stepped_original_instructions'],
                original_patches=result['original_instruction_patches'],commands=commands,
                compared_outputs=list(ABI_KEYS)+['instructions','split stores','whole retained banks'])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')
    print(f'Inline sphere bounds: all {len(sites)} original sites, {report["comparisons"]} comparisons')


if __name__=='__main__':
    main()
