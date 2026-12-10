#!/usr/bin/env python3
"""Qualify the two cold vehicle descriptor call instructions and real child frames."""

import argparse
from collections import Counter
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import struct
from unittest.mock import patch

from instrument_native_execution import instrument_translation
import native_vehicle_contact_filter_20f9a0_replacements as contact_filter
import native_vehicle_descriptor_decrement_20fa84_replacements as decrement
import native_vehicle_descriptor_query_20f9b5_replacements as query
import native_vehicle_descriptor_result_20f9fd_replacements as result
import native_vehicle_explicit_calls_replacements as calls
from specialize_native_operands import specialize
from validate_native_vehicle_wheel_offset_20e414 import COMPOSITION, ROOT, SOURCE, run


EDGES = ((0x20b0f8,0x229a90,0x22e390),(0x20b17f,0x22b5a0,0x22fea0))
CALL_PINS = ('e893e90100','e81c040200')
FIXTURE = 'tests/native_tu15_vehicle_descriptor_call_handoffs_tests.cpp'
CHILD = 'src/physics/vehicles/physics_vehicle_constraint_cleanup_tu15_generated.cpp'
HEADER = 'src/physics/vehicles/native_tu15_vehicle_explicit_calls.hpp'
FLAG = 'HALO2_REFERENCE_VEHICLE_EXPLICIT_CALLS'
DELTA = 0x4900
REGIONS = tuple((address,4096) for address in (0x46a000,0x4ec000,0x51d000,0x52b000,0x62000000,0x64000000,0x65000000))


def original_call(edge):
    return calls.prepared_call(*edge)


def bound_call(edge):
    return calls.bound_call(*edge).replace(original_call(edge),calls.prepared_call(*edge,atomic=True),1)


def exports():
    wrappers = []
    for name,edge in zip(('first','second'),EDGES,strict=True):
        for mode,body in (('retained',calls.prepared_call(*edge,atomic=True)),('selected',bound_call(edge))):
            wrappers.append(f'static std::uint32_t {mode}_{name}(MotionState &s) {{\n{body}\n'
                            f'    return 0x{edge[0]+DELTA+5:x}u;\n}}\n')
    return ''.join(wrappers)


def fixtures(variants):
    rows = []
    for site,_,target in EDGES:
        for shape in range(variants):
            for mode in range(6):
                banks = {address:bytearray(size) for address,size in REGIONS}

                def put(address,value,width=4):
                    offset = address & 4095
                    banks[address-offset][offset:offset+width] = (value&((1<<(8*width))-1)).to_bytes(width,'little')

                stack, record, output = 0x62000400+(shape&7), 0x64000200, 0x64000600
                pool, component, object_headers, headers, object_ptr, clock_data = (
                    0x65000100,0x65000300,0x65000500,0x65000600,0x65000700,0x65000900)
                put(0x52be5c,pool)
                put(pool+0x44,component)
                put(0x4ecbd0,object_headers)
                put(object_headers+0x44,headers)
                put(headers+8,object_ptr)
                put(0x51df54,clock_data)
                put(0x46a0cc,0x3f000000)
                put(record+0x24,0)
                put(record+0x9c,-1,2)
                put(record+0xd,0xff if shape%3==0 else 0,1)
                put(component+0x18,0xff if shape%3==2 else 0,1)
                put(component+0x74,1)
                put(component+0x8c,0)
                put(record+0xc,0,1)
                put(record+0x11,0,1)
                for offset in (0x1c,0x1e,0x20):
                    put(record+offset,(0,0x7e,0x7f,0x80)[shape%4],1)
                put(record+0x38,-1)
                put(record+0x3c,-1)
                for n in range(5):
                    put(output+n*4,0x84824300+shape+n)
                arguments = ([record,output+0x10,output,output+4] if target==0x22e390
                             else [output,output+4,output+8])
                for n,value in enumerate(arguments):
                    put(stack+n*4,value)
                identifier = len(rows)
                extended = struct.pack('<QH',0xa000000000000000,0x3fff).hex()
                row = dict(id=identifier,name=f'{site+DELTA:x}/{shape}/{mode}',entry=site+DELTA,target=target,mode=mode,
                    arguments=arguments,gp=[0x40203040,0x50203040,0x60203040,record,stack,0x70203040,output+8,record],
                    xmm=[[0x43234560+16*n+k+identifier for k in range(4)] for n in range(8)],
                    eflags=0x202|((identifier*53)&0xcd5),before_fp=[0x27f|((shape&3)<<10),((shape&7)<<11),0x1f80|((shape&3)<<13)],
                    live_x87=[extended] if shape%2 else [],return_pc=arguments[0],matrix=arguments[1],source=arguments[2],
                    stack_arguments=arguments[3:],max_steps=200,strict_writes=True,
                    stop_before_entries=[target if mode==4 else site+DELTA+5],
                    banks=[dict(address=address,before=data.hex()) for address,data in banks.items()])
                phases = {1:'before_write',2:'before_write',3:'after_write',5:'before_read'}
                if mode in phases:
                    row['fault'] = dict(phase=phases[mode],ordinal=0)
                rows.append(row)
    return rows


def hardware(binary,input_path,rows,scratch):
    from validate_native_tu15_prt_helpers import PIN, physical_original
    from validate_native_vehicle_motion_prologue_tu15 import NEW_DEFAULT, Xbe, _Code

    image = Xbe(NEW_DEFAULT)
    if sha256(image.data).hexdigest()!=PIN:
        raise ValueError('Descriptor calls original image pin changed')
    code = _Code(image,'.text')
    for edge,expected in zip(EDGES,CALL_PINS,strict=True):
        site,_,target = edge
        insn = code.at(site+DELTA)
        if insn.bytes.hex()!=expected or insn.mnemonic!='call' or insn.operands[0].imm!=target or insn.size!=5:
            raise ValueError(f'Descriptor CALL bytes or direction changed at {site+DELTA:x}')
    trace = [dict(entry=target,arguments=4-index,gp=True,xmm=True) for index,(_,_,target) in enumerate(EDGES)]
    original,authority = physical_original(image,rows,scratch,entries=(0x20e350,0x22e390,0x22fea0),regions=REGIONS,
        trace_calls=trace,trace_extended=True,capture_boundary_x87=True)
    command = [binary,input_path,'hardware']
    selected = json.loads(run(command,scratch,dict(os.environ,**{FLAG:''})))
    retained = json.loads(run(command,scratch,dict(os.environ,**{FLAG:'1'})))
    if selected!=retained:
        raise ValueError('Explicit call rollback changed descriptor child frames')
    returned, faults, returns_by_instruction = Counter(),Counter(),Counter()
    for row,physical,native in zip(rows,original['cases'],selected,strict=True):
        identity = row['name']
        exit = dict(gp=physical['boundary_gp'],eflags=physical['boundary_eflags']&0xcd5,xmm=physical['boundary_xmm'],
            fp=physical['after_fp'],live_x87=physical['boundary_x87'])
        if (native['exit']!=exit or native['stores']!=physical['writes'] or native['banks']!=physical['banks'] or
                native['seen']!=physical['executed_sites']):
            fields = [name for name,value in exit.items() if native['exit'][name]!=value]
            fields += [name for name,peer in (('stores','writes'),('banks','banks'),('seen','executed_sites')) if native[name]!=physical[peer]]
            raise ValueError(f'Descriptor call {identity} changed physical fields {fields}')
        mode = row['mode']
        if mode in (0,5):
            if len(physical['calls'])!=1:
                raise ValueError(f'Descriptor call {identity} missed its original child')
            entry = physical['calls'][0]
            entry['eflags'] &= 0xcd5
            if native['child']!=entry:
                raise ValueError(f'Descriptor call {identity} changed the genuine child entry ABI')
        elif mode==4:
            entry = dict(exit,entry=row['target'],arguments=row['arguments'])
            if native['child']!=entry or physical['stopped_at']!=row['target']:
                raise ValueError(f'Descriptor call {identity} changed the child-entry prefix')
        elif native['child'] is not None:
            raise ValueError(f'Descriptor call {identity} entered a child after parent write rejection')
        if mode:
            if not native['stopped'] or native['continuation']:
                raise ValueError(f'Descriptor call {identity} completed after interruption')
            if mode==4:
                if not physical['completed'] or native['cursor']!=row['target']:
                    raise ValueError(f'Descriptor call {identity} changed the first child observation')
            elif (physical['completed'] or native['cursor']!=physical['boundary']['instruction'] or
                  (mode==3 and physical['stopped_at']!=row['target'])):
                raise ValueError(f'Descriptor call {identity} changed the original interrupted PC')
            faults[('parent_preimage','parent_write','parent_observer','child_entry','child_first_read')[mode-1]]+=1
        else:
            if not physical['completed'] or native['continuation']!=physical['stopped_at'] or native['continuation']!=row['entry']+5:
                raise ValueError(f'Descriptor call {identity} reached a different physical return')
            child_return = max(physical['executed_sites'])
            instruction = code.at(child_return)
            if instruction.mnemonic!='ret' or instruction.operands[0].imm!=4*len(row['arguments']):
                raise ValueError(f'Descriptor call {identity} changed the child stack cleanup instruction')
            returns_by_instruction[f'{child_return:x}']+=1
            returned[f'{row["target"]:x}->{native["continuation"]:x}']+=1
    return dict(passed=True,authority=authority,case_count=len(rows),child_return_pairs=dict(returned),
        return_instructions=dict(returns_by_instruction),fault_prefixes=dict(faults),matched_rollback=True,
        original_image_sha256=PIN,ordered_stores=sum(len(case['writes']) for case in original['cases']))


def qualify(args,scratch,report):
    canonical = (ROOT/SOURCE).read_text()
    ordinary, metadata = specialize(canonical)
    owners = metadata['native_spatial_owners']
    sites = [f'{site+DELTA:x}' for site,_,_ in EDGES]
    staged = not any(site in owners for site in sites)
    if staged:
        if not args.staged:
            raise ValueError('Descriptor calls are missing from the active production catalog')
        for edge in EDGES:
            if ordinary.count(original_call(edge))!=1:
                raise ValueError('Prepared descriptor call operand or image selection changed')
            ordinary = ordinary.replace(original_call(edge),bound_call(edge),1)
    elif any(owners.count(site)!=1 for site in sites):
        raise ValueError('Descriptor calls were partially or repeatedly bound')
    for edge in EDGES:
        if ordinary.count(bound_call(edge))!=1:
            raise ValueError('Explicit descriptor call alias changed')
    remap_text = (ROOT/COMPOSITION).read_text().split('vehicle_sites={{\n',1)[1].split('}};',1)[0]
    remap = re.findall(r'\{0x([0-9a-f]+)u,0x([0-9a-f]+)u\}',remap_text)
    if any(remap.count((f'{entry:x}',f'{entry+DELTA:x}'))!=1 for entry,_,_ in EDGES):
        raise ValueError('Descriptor call instruction remap changed')
    if not staged:
        for module,name in ((contact_filter,'20f9a0'),(query,'20f9b5'),(result,'20f9fd'),(decrement,'20fa84')):
            if module.install(canonical,ordinary)!=(ordinary,[name]):
                raise ValueError(f'Descriptor calls changed predecessor binding {name}')
    report.update(staged=staged,alias_sha256=sha256(ordinary.encode()).hexdigest(),call_sites=sites,
        child_sha256=sha256((ROOT/CHILD).read_bytes()).hexdigest(),header_sha256=sha256((ROOT/HEADER).read_bytes()).hexdigest(),
        fixture_sha256=sha256((ROOT/FIXTURE).read_bytes()).hexdigest(),profiles={})
    (scratch/'vehicle_descriptor_call_handoffs.inc').write_text(exports())
    rows = fixtures(args.variants)
    input_path = scratch/'cases.json'
    input_path.write_text(json.dumps(rows,separators=(',',':')))
    flags = ['-std=c++20','-O2','-g0','-fno-fast-math','-ffp-contract=off','-frounding-math',
             *(f'-I{path}' for path in (ROOT/'include',ROOT/'src',ROOT/'tests',scratch))]
    if args.full_syntax:
        if staged:
            with patch('specialize_native_operands.specialize',return_value=(ordinary,metadata)):
                accounted,manifest,_=instrument_translation(ordinary,canonical,SOURCE,ROOT)
        else:
            accounted,manifest,_=instrument_translation(ordinary,canonical,SOURCE,ROOT)
        owner, = (row for row in manifest['functions'] if row['symbol']=='209a50')
        if owner['literal_sites']!=1452 or owner['dynamic_instruction_forwarders']:
            raise ValueError('Descriptor call alias changed accounted owner identity')
        for name,value in (('ordinary',ordinary),('accounted',accounted)):
            path = scratch/f'{name}.cpp'
            path.write_text(value)
            run([args.compiler,*flags,'-fsyntax-only',path],scratch)
        report['accounted_alias_sha256']=sha256(accounted.encode()).hexdigest()
    for name,extra in (('release',[]),('sanitized',['-O1','-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-pie','-no-pie'])):
        binary = scratch/name
        run([args.compiler,*flags,*extra,ROOT/FIXTURE,ROOT/CHILD,'-o',binary],scratch)
        report['profiles'][name]=json.loads(run([binary,input_path,'native'],scratch,dict(os.environ,**{FLAG:''})))
        if args.hardware and name=='release':
            report['hardware']=hardware(binary,input_path,rows,scratch)
    report['passed']=True


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler',default='c++')
    parser.add_argument('--variants',type=int,default=4)
    parser.add_argument('--full-syntax',action='store_true')
    parser.add_argument('--hardware',action='store_true')
    parser.add_argument('--staged',action='store_true')
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    report=dict(passed=False,scratch=str(scratch),compiler=args.compiler)
    try:
        qualify(args,scratch,report)
    except BaseException as error:
        report['error']=str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
