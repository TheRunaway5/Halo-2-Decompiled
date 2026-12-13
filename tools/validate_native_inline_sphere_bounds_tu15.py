#!/usr/bin/env python3
"""Execute real TU1.5 inline sphere bounds and compound dispatch on i386."""

import argparse
from copy import deepcopy
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import struct
import subprocess

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

import validate_native_shape_bounds_tu15 as reference


ROOT = reference.ROOT
CHILD, COMPOUND = 0x306de0, 0x306170
CHILD_TABLE, COMPOUND_TABLE = 0x462060, 0x461f98
CHILD_BODY = '3acda57c1ec8d20319d204c60a01cefb0ea0421b2cd9989554502c3cc9981dc4'
PARENT_BODY = '956bf4ccc438645e9b1319d033b11cb5a48c539f4b34937b76fd2a15a7a24c97'
SHAPE, LIST, FIRST, SECOND = (reference.BASE + offset for offset in (0xc00, 0xd00, 0xe00, 0x1000))


def metadata(image):
    result = reference.metadata(image)
    code = reference._Code(image, '.text')
    names = {name:i for i,name in enumerate(('eax','ecx','edx','ebx','esp','ebp','esi','edi'))}
    for entry, count, pin in ((COMPOUND, 50, PARENT_BODY), (CHILD, 76, CHILD_BODY)):
        addresses = sorted(reference.complete_body(code, entry).code)
        assert len(addresses) == count
        assert sha256(b''.join(code.at(pc).bytes for pc in addresses)).hexdigest() == pin
        result['body_sites'].append(count)
        for pc in addresses:
            instruction = code.at(pc)
            operands = []
            for operand in instruction.operands:
                if operand.type != X86_OP_MEM or instruction.mnemonic == 'lea':
                    continue
                assert not operand.mem.segment
                if instruction.mnemonic == 'movaps':
                    access = CS_AC_WRITE if instruction.operands[0].type == X86_OP_MEM else CS_AC_READ
                else:
                    access = operand.access
                base, index = instruction.reg_name(operand.mem.base), instruction.reg_name(operand.mem.index)
                operands.append(dict(base=names.get(base,-1),index=names.get(index,-1),scale=operand.mem.scale,
                                     displacement=operand.mem.disp&0xffffffff,bytes=operand.size,
                                     read=bool(access & CS_AC_READ),write=bool(access & CS_AC_WRITE)))
            result['sites'].append(dict(instruction=pc,bytes=instruction.bytes.hex(),operands=operands))
    assert struct.unpack('<I',image.read(CHILD_TABLE+24,4))[0] == CHILD
    assert struct.unpack('<I',image.read(COMPOUND_TABLE+24,4))[0] == COMPOUND
    return result


def cases(image):
    rows = []
    seeds = [case for case in reference.cases(image) if case['entry'] == 0x306760 and
             not case['alignment_fault']]
    for seed in seeds:
        for entry in (CHILD, COMPOUND):
            row = deepcopy(seed)
            index = len(rows)
            row.update(id=index, name=f'{entry:x}_{seed["name"]}', entry=entry)
            base = next(bank for bank in row['banks'] if bank['address'] == reference.BASE)
            payload = bytearray.fromhex(base['before'])
            rng = random.Random(0x306de0 + index)
            def put(address, *values):
                struct.pack_into('<'+'I'*len(values),payload,address-reference.BASE,*values)
            shape = FIRST if entry == CHILD else SHAPE
            row['shape'] = row['gp'][1] = shape
            n = (index//2)%11
            for child, count in ((FIRST,n-2),(SECOND,8-n//2)):
                put(child,CHILD_TABLE,0x00800000,0,count&0xffffffff)
                for offset in range(8):
                    pos = rng.uniform(-7.0,7.0),rng.uniform(-7.0,7.0),rng.uniform(-7.0,7.0),rng.uniform(-1.5,1.5)
                    bits = struct.unpack('<4I',struct.pack('<4f',*pos))
                    put(child+0x10+offset*16,*bits)
            if 'fault_seed' in seed['name']:
                put(FIRST+0xc,4)
                put(SECOND+0xc,4)
            put(SHAPE,COMPOUND_TABLE,0x00800000,0,LIST,int(index%8!=1)+1,0x80000002)
            put(LIST,FIRST,0,SECOND,0)
            if index%9==0:
                put(FIRST+0x1c,0x7fc11234)
                put(SECOND+0x38,0x7f801234)
            if seed['name'].startswith('alias_') and index%4==0:
                row['output']=row['arguments'][-1]=FIRST+0x10
            if entry == COMPOUND:
                private=((row['gp'][4]-4)&~15)-0x20
                row['banks'].append(dict(address=private,before=bytes(range(32)).hex()))
            base['before']=payload.hex()
            rows.append(row)
    for comparison in ('matrix','row','output'):
        row=deepcopy(next(row for row in rows if row['entry']==CHILD and 'fault_seed' in row['name']))
        row.update(id=len(rows),name=f'nonaligned_{comparison}',alignment_fault=True)
        if comparison == 'matrix':
            row['transform']=row['arguments'][0]=reference.MATRIX+4
        elif comparison == 'row':
            row['shape']=row['gp'][1]=FIRST-4
            base=next(bank for bank in row['banks'] if bank['address']==reference.BASE)
            payload=bytearray.fromhex(base['before'])
            struct.pack_into('<I',payload,FIRST-4+0xc-reference.BASE,1)
            base['before']=payload.hex()
        else:
            row['output']=row['arguments'][-1]=reference.OUTPUT+4
        rows.append(row)
    return rows


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    image=reference.Xbe(reference.NEW_DEFAULT)
    assert sha256(image.data).hexdigest()==reference.NEW_PIN
    reference.CONSTANTS=(*reference.CONSTANTS,(CHILD_TABLE,0x1c),(COMPOUND_TABLE,0x1c))
    meta=metadata(image)
    prepared=reference.prepare(image,meta,scratch)
    rows=reference.geometry.physical(prepared,cases(image),'complete')
    prefixes=[]
    for row in (item for item in rows if 'fault_seed' in item['name']):
        for phase, events in (('before_read',row['reads']),('before_write',row['writes']),('after_write',row['writes'])):
            for index,_ in enumerate(events):
                case=deepcopy(row)
                case.update(id=len(rows)+len(prefixes), name=f'{row["name"]}_{phase}_{index:02d}',
                            fault=dict(phase=phase,ordinal=index))
                prefixes.append(case)
    rows+=reference.geometry.physical(prepared,prefixes,'prefixes')
    fixture=scratch/'inline-bounds.json'
    fixture.write_text(json.dumps(dict(image_sha256=reference.NEW_PIN,body_sites=meta['body_sites'],cases=rows),
                                  separators=(',',':')))
    test=(ROOT/'tests/native_tu15_shape_bounds_tests.cpp').read_text()
    test=test.replace('#include "halo2/native_tu15_shape_bounds.hpp"','#include "halo2/native_tu15_compound_shape_bounds.hpp"')
    test=test.replace('J::array({48,13,25,3,48,40})','J::array({48,13,25,3,48,40,50,76})')
    test=test.replace('case 0x306690:', 'case 0x306de0:native_tu15_inline_sphere_shape_bounds(m,shape,transform,margin,out,fp,observer);break;'
                      'case 0x306170:native_tu15_compound_shape_bounds(m,shape,transform,margin,out,{((sp-4u)&~15u)-0x20u},fp,services,observer);break;'
                      'case 0x306690:')
    test=test.replace('alignment=message==','alignment=message=="Native TU1.5 compound bounds requires actual aligned vector storage"||message==')
    driver=scratch/'inline-bounds.cpp'
    driver.write_text(test)
    source=ROOT/'src/physics/native_tu15_compound_shape_bounds.cpp'
    commands=[]
    for name in ('g++','clang++'):
        binary=scratch/f'{name}-bounds'
        command=[name,'-std=c++20','-O1','-fno-fast-math','-ffp-contract=off','-frounding-math','-Iinclude',
                 str(driver),str(source),'src/physics/native_tu15_shape_bounds.cpp','src/physics/native_tu15_geometry.cpp',
                 '-o',str(binary)]
        subprocess.run(command,check=True,timeout=180)
        result=subprocess.check_output([binary,fixture],text=True,timeout=140)
        print(result.strip())
        commands.append(command)
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(dict(scratch=str(scratch),original_sha256=reference.NEW_PIN,
        original_inline_body_sha256=CHILD_BODY,original_compound_body_sha256=PARENT_BODY,
        native_sha256=sha256(source.read_bytes()).hexdigest(),commands=commands,original_cases=len(rows),
        successful_original_cases=sum(row['completed'] for row in rows),
        original_instructions=sum(row['original_instructions'] for row in rows),
        ordered_original_reads=sum(len(row['reads']) for row in rows),
        ordered_original_stores=sum(len(row['writes']) for row in rows),
        fault_prefixes=len(prefixes),vtable_methods={hex(CHILD_TABLE):hex(CHILD),hex(COMPOUND_TABLE):hex(COMPOUND)},
        original_patches=[],retained_large_artifacts=[]),indent=2)+'\n')


if __name__=='__main__':
    main()
