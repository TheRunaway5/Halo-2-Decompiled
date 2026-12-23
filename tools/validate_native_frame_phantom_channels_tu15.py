#!/usr/bin/env python3
"""Compare BE610's channel callers and Scene transfer with the English TU1.5 instructions."""
import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import sys
import tempfile

import capstone
from validate_native_collection_math_tu15 import PIN, ROOT, SOURCES, fingerprints, physical_original, sha
from model_light_source_native_replacements import replace_model_light_source
from native_object_subtree_replacements import admitted
from research_mp_sandbox_update_functions import Xbe

TEST = 'tests/native_tu15_frame_phantom_channels_tests.cpp'
SCENE = 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
SUPPORT = 'src/physics/physics_live_support_tu15_generated.cpp'
WORLD = 'src/physics/physics_live_world_tu15.cpp'
PINS = {
    (0xbe70e, 0xbe74c): '13ce1eeac8a4203152f2a72a2c8e6d047215f617cb7695b08de1e9189af9ea8a',
    (0x1d8c80, 0x1d8cca): 'b0fd1486ebf7c302fc2b76100390d2d81e867143ae38b5e1862a82215f11e17f',
    (0x1d8d80, 0x1d8dca): 'bfeb2cd6c57b912d24624dbba1f654df0b4b166bb8660713877575fa6d06d2d4',
}
STACK, DATA, GLOBALS = 0x600fe000, 0x61000000, 0x474000
BASES = STACK, DATA, GLOBALS
TOP = STACK + 0x800
LINEAR, ANGULAR = 0xbe70e, 0xbe727
MODES = ('direct', 'alias', 'record', 'guard', 'observer', 'after', 'missing', 'readonly', 'bounds',
         'watched', 'serial', 'trace', 'nested', 'changed', 'shadow', 'verify', 'split', 'wrong_owner')
SPECIAL = (0, 0x80000000, 1, 0x80000001, 0x3f800000, 0x007fffff, 0x00800000, 0x7f800000,
           0xff800000, 0x7f800123, 0xffc05678, 0x7f7fffff)
STRIDE = 188 + 4096*len(BASES) + 20 + 8*16
CHANNEL_WRITES = (0x26, 0x28, 0x2d), (0x3b, 0x40, 0x46)

def digest(data):
    return hashlib.sha256(data).hexdigest()

def sources():
    files = fingerprints(f'#include "{Path(TEST).name}"\n', __file__)
    for path in (WORLD, SCENE, SUPPORT, 'tools/native_object_subtree_replacements.py',
                 'tools/model_light_source_native_replacements.py', 'tools/native_selected_operand_binding.py',
                 'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
                 'tools/oracle_native_campaign_screen_lifecycle_tu15.py', 'tools/research_mp_sandbox_update_functions.py'):
        files[path] = sha(ROOT/path)
    return files

def checked_scene():
    world = (ROOT/WORLD).read_text()
    caller = (ROOT/SUPPORT).read_text()
    scene = (ROOT/SCENE).read_text()
    if 'be610' not in admitted(caller) or replace_model_light_source(scene) != scene:
        raise ValueError('Changed LiveSupport or Scene binding')
    for text in ('object_updates.emplace(frame_owner, services(), this, valid_frame_transfer);',
                 'if(source_scene_device_constructor_tu15_owns_entry(c.target))'):
        if world.count(text) != 1:
            raise ValueError('Changed World binding')
    return '\n'.join(re.search(rf'^static void run_{name}\(WorldState &s\) \{{.*?^\}}',scene,re.M|re.S)[0]
                     for name in ('1d8c80','1d8d80')) + '\n'

def cases(image, count):
    rows, payload = [], bytearray()
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    decoder.detail = True

    def add(entry, sample, mode='direct', *, pair=False, alias='', stop=0, gap=0, trigger=0):
        angular = entry == ANGULAR
        disabled = sample & 1
        rng = random.Random(0xbe718 + sample + entry)
        banks = {base:bytearray(rng.randbytes(4096)) for base in BASES}
        def put(at,value,fmt='I'):
            struct.pack_into('<'+fmt,banks[at&~4095],at&4095,value)
        output = TOP + (0x1c if angular else 0x28)
        delta = 0x50 if angular else 0x40
        component = DATA+0x40
        records = DATA+0x181+(sample%16)
        descriptor = DATA+0x300+(sample%8)
        data = DATA+0x5c1+(sample%16)
        default = DATA+0x70a+(sample%4)
        if alias == 'descriptor':
            descriptor = output-0x3c
        if alias == 'flags':
            component = output-4
        if alias in ('return','src'):
            base = TOP-4 if alias=='return' else output-4
            if disabled:
                default = base
            else:
                data = base-delta
        put(component+4, 2 if sample&2 else 0)
        put(component+0x70,records)
        put(records+0x40,descriptor)
        put(descriptor+0x3c,data)
        put(descriptor+0x40,(1,0x7f,0x80,0xff)[(sample>>1)&3] if disabled else 0,'B')
        put(0x474d04,default)
        for i,base in enumerate((data+0x40,data+0x50,default,DATA+0x950)):
            for j in range(3):
                put(base+4*j,SPECIAL[(sample+i*3+j)%len(SPECIAL)] if sample < 20 else rng.getrandbits(32))
        if alias == 'descriptor':
            # First publication replaces both descriptor fields. The second
            # channel must select the new vector after re-reading the flag.
            put(data+0x40,DATA+0x900)
            put(data+0x44,0)
        if alias == 'flags':
            put(data+0x40,2)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[4], gp[5] = TOP,component
        eflags = 0x202 | rng.getrandbits(12)&0x8d5
        xmm = [[rng.getrandbits(32) for _ in range(4)] for _ in range(8)]
        fp = [(0x7f,0x27f,0x37f)[sample%3] | ((sample%4)<<10),
              0x4100 | ((sample&1)<<9) | (sample&63),
              0x1f80 | (((sample//4)%4)<<13) | (0x8040 if sample&16 else 0) | (sample&63)]
        head = struct.unpack_from('<3I',banks[STACK],TOP-STACK)
        end = 0xbe736 if angular or pair else 0xbe71d
        if stop:
            end = stop
            if mode=='after':
                op = next(decoder.disasm(image.read(stop,15),stop))
                end = op.operands[0].imm if op.mnemonic=='call' else stop+op.size
        units = 1+int(pair and not (sample&2) and alias!='flags')
        native = units if mode=='direct' else int(alias=='descriptor')
        name = f'{entry:x}-{sample}-{mode}-{alias}-{stop:x}-{int(pair)}-{gap:x}'
        rows.append(dict(id=len(rows),name=name,entry=entry,gp=gp,eflags=eflags,xmm=xmm,
                         before_fp=fp,live_x87=[],return_pc=head[0],matrix=head[1],source=head[2],
                         stop_pc=end,stop_before_entries=[],stop=stop,trigger=trigger,mode=mode,pair=pair,sample=sample,
                         alias=alias,units=units,native=native,disabled=disabled,output=output,
                         banks=[dict(address=k,before=v.hex()) for k,v in banks.items()],max_steps=120))
        payload.extend(struct.pack('<50I',entry,MODES.index(mode),stop,gap,trigger,pair,
                                   *gp,eflags,*fp,*sum(xmm,[])))
        for bank in banks.values():
            payload.extend(bank)

    for sample in range(count):
        add(LINEAR,sample)
        add(ANGULAR,sample)
        add(LINEAR,sample,pair=True)
        add(LINEAR,sample,'record',pair=True)
    add(LINEAR,0,'alias',pair=True,alias='descriptor')
    add(LINEAR,0,pair=True,alias='flags')
    for entry,pc,site,delta in ((LINEAR,0x1d8c80,0xbe718,0x40),(ANGULAR,0x1d8d80,0xbe72f,0x50)):
        for sample in (0,1):
            output = TOP+(0x1c if entry==ANGULAR else 0x28)
            for alias in ('src','return'):
                add(entry,sample,'alias',alias=alias)
            for mode in ('record','guard','observer','bounds','watched','serial','trace','nested',
                         'changed','shadow','verify','wrong_owner'):
                add(entry,sample,mode)
            add(entry,sample,'split',gap=output+6)
            vector = DATA+0x70a+sample if sample else DATA+0x5c1+delta
            add(entry,sample,'split',gap=vector+3)
            writes = [site]+[pc+off for off in CHANNEL_WRITES[sample]]
            for index,at in enumerate(writes):
                gap = TOP-4 if not index else output+4*(index-1)
                for mode in ('guard','observer','after'):
                    add(entry,sample,mode,stop=at,trigger=index+1)
                for mode in ('missing','readonly'):
                    add(entry,sample,mode,stop=at,gap=gap+3)
            reads = [(0,DATA+0xb0),(9,DATA+0x181+sample+0x40),(13,DATA+0x340+sample)]
            reads += [(0x33,0x474d04),(0x39,vector),(0x3d,vector+4),(0x43,vector+8)] if sample else [
                (0x14,DATA+0x33c),(0x17,vector+8),(0x1c,vector+4),(0x24,vector)]
            for off,at in reads:
                add(entry,sample,'missing',stop=pc+off,gap=at)
    return rows,payload


# The record-pointer and descriptor-byte reads immediately follow SHL EAX,5.
# Preserve the raw stopped flags on both hosts. Exercise both complete words
# at these exact continuations, through the TEST DL,DL and the original RET.
SHIFT_READS = (0x1d8c89,0x1d8c8d,0x1d8d89,0x1d8d8d)
def shift_resumes(rows):
    resumes = []
    for row in rows:
        if row['stop'] not in SHIFT_READS:
            continue
        for eflags in (0x246,0x256):
            r = copy.deepcopy(row)
            angular = row['entry']==ANGULAR
            target = 0xbe734 if angular else 0xbe71d
            r.update(id=len(rows)+len(resumes),entry=row['stop'],stop_pc=target,eflags=eflags,
                     name=f'resume-{row["name"]}-{eflags:x}')
            stack = bytearray.fromhex(r['banks'][0]['before'])
            body = bytes.fromhex(r['banks'][1]['before'])
            struct.pack_into('<I',stack,TOP-4-STACK,target)
            r['banks'][0]['before'] = stack.hex()
            r['return_pc'],r['matrix'],r['source'] = struct.unpack_from('<3I',stack,TOP-4-STACK)
            regs = r['gp']
            regs[4] = TOP-4
            regs[1] = row['output']
            regs[2] = struct.unpack_from('<I',body,regs[5]+0x70-DATA)[0]
            regs[0] = struct.unpack_from('<I',body,regs[2]+0x40-DATA)[0] if row['stop']&4 else 0
            if not angular:
                regs[7] = 0
            resumes.append(r)
    if len(resumes)!=16:
        raise ValueError('Missing stopped SHL controls')
    return resumes

def compare_resumes(rows,resumes,results):
    selected = [r for r in rows if r['stop'] in SHIFT_READS]
    summary = []
    for n,row in enumerate(selected):
        stopped = results[row['id']]
        for start in resumes[2*n:2*n+2]:
            if (start['entry']!=stopped['stopped_at'] or start['gp']!=stopped['boundary_gp']
                    or start['xmm']!=stopped['boundary_xmm'] or start['before_fp']!=stopped['after_fp']
                    or start['live_x87']!=stopped['boundary_x87']
                    or {b['address']:b['before'] for b in start['banks']}!=
                       {b['address']:b['after'] for b in stopped['banks']}):
                raise ValueError(f'Wrong resume state for {start["name"]}')
        zero,one = results[len(rows)+2*n:len(rows)+2*n+2]
        if not zero['completed'] or not one['completed']:
            raise ValueError('Original channel resume did not complete')
        fields = ('boundary_gp','boundary_eflags','after_fp','boundary_xmm','boundary_x87','stopped_at',
                  'executed_sites','writes','banks','live_x87_unchanged')
        if any(zero[k]!=one[k] for k in fields):
            raise ValueError('Original channel consumes the interrupted AF difference')
        if not zero['executed_sites'] or row['stop'] not in zero['executed_sites']:
            raise ValueError('Wrong channel resume')
        summary.append(dict(case=row['name'],original_stopped=hex(stopped['boundary_eflags']),
                            resume_words=['0x246','0x256'],endpoint=hex(zero['stopped_at']),
                            final_eflags=hex(zero['boundary_eflags']),writes=len(zero['writes'])))
    return summary


def check(row, original, packet, reference, literal, flags):
    mode, stop = row['mode'], row['stop']
    if not original['completed'] or original['id'] != row['id'] or not original['live_x87_unchanged'] or original['boundary_x87']:
        raise ValueError('Invalid original channel continuation')
    h = struct.unpack_from('<47I',packet)
    pc,serial,depth = h[:3]
    errors = {}
    def compare(key,actual,expected):
        if actual!=expected:
            errors[key] = [actual,expected]
    compare('original endpoint',original['stopped_at'],row['stop_pc'])
    compare('depth',depth,0)
    compare('gp',list(h[3:11]),original['boundary_gp'])
    if stop in SHIFT_READS:
        raw = h[11],original['boundary_eflags']
        flags.append([row['name'],hex(raw[0]),hex(raw[1])])
        if raw not in ((0x246,0x246),(0x246,0x256)):
            errors['shift_eflags'] = raw
    else:
        compare('eflags',h[11],original['boundary_eflags'])
    compare('fp',list(h[12:15]),original['after_fp'])
    compare('xmm',[list(h[k:k+4]) for k in range(15,47,4)],original['boundary_xmm'])
    before = {b['address']:bytearray.fromhex(b['before']) for b in row['banks']}
    after = {b['address']:bytes.fromhex(b['after']) for b in original['banks']}
    events = []
    for write in original['writes']:
        at = write['address']
        old, new = (bytes.fromhex(write[k]) for k in ('before','written'))
        base,n = at&~4095, at&4095
        if base!=STACK or len(old)!=4 or len(new)!=4 or before[base][n:n+4]!=old:
            raise ValueError(f'{row["name"]} changed channel store width or location')
        before[base][n:n+4] = new
        events.append(struct.pack('<II4s4s',write['instruction'],at,old,new))
    pos = 188+4096*len(BASES)
    children,recorded,attempts,attempted,failed = struct.unpack_from('<5I',packet,pos)
    compare('failure',failed,int(bool(stop)))
    compare('serial',serial,len(events)+int(bool(stop) and mode=='observer'))
    if before!=after or packet[188:pos]!=b''.join(after[base] for base in BASES):
        errors['bytes'] = [digest(packet[188:pos]),digest(b''.join(after[base] for base in BASES))]
    if mode in ('record','after'):
        compare('recorded',recorded,len(events))
        if packet[pos+20:pos+20+16*recorded]!=b''.join(events):
            errors['record_order'] = True
    else:
        compare('recorded',recorded,0)
    if mode in ('guard','observer'):
        compare('watches',attempts,row['trigger'] or len(events))
        if stop:
            compare('attempted',attempted,TOP-4 if row['trigger']==1 else row['output']+(row['trigger']-2)*4)
    else:
        compare('watches',attempts,0)
    unit_count = row['units']
    target = 0x1d8d80 if row['entry']==ANGULAR else 0x1d8c80
    site = 0xbe72f if target==0x1d8d80 else 0xbe718
    calls = unit_count-int(stop==site)
    compare('checked',children,calls-(0 if reference else row['native']))
    if not stop:
        targets = [target]+([0x1d8d80] if unit_count==2 else [])
        compare('targets',[call['entry'] for call in original['calls']],targets)
        ordered = []
        for c in targets:
            ordered.append(0xbe718 if c==0x1d8c80 else 0xbe72f)
            ordered.extend(c+delta for delta in CHANNEL_WRITES[row['disabled']])
        compare('store sites',[w['instruction'] for w in original['writes']],ordered)
        for c in original['calls']:
            gp = c['gp']
            linear = c['entry']==0x1d8c80
            if c['arguments'] or gp[0]!=0 or gp[4]!=TOP-4 or gp[1]!=TOP+(0x28 if linear else 0x1c) or \
               gp[2]!=row['gp'][5] or gp[5]!=gp[2] or (linear and gp[7]):
                raise ValueError(f'{row["name"]} wrong original arguments')
    if stop:
        expected_pc = stop if literal else site
    elif row['pair'] and unit_count==1:
        expected_pc = 0xbe71d
    elif literal:
        expected_pc = (0x1d8d80 if unit_count==2 else target)+(0x49 if row['disabled'] else 0x32)
    else:
        expected_pc = 0xbe72f if unit_count==2 else site
    compare('pc',pc,expected_pc)
    return errors

def exercise(binary, rows, originals, payload, switch, baseline=None):
    env = {k:v for k,v in os.environ.items()if not k.startswith('HALO2_') or k=='HALO2_TEST_SCRATCH'}
    env['HALO2_NATIVE_FRAME_TICK_STATS']='1'
    if switch:
        env[switch]='1'
    run = subprocess.run([str(binary)],input=payload,capture_output=True,env=env,timeout=120)
    trace = run.stderr.decode()
    if run.returncode or len(run.stdout)!=STRIDE*len(rows):
        raise ValueError(f'Native channel process {switch} exit {run.returncode}, {len(run.stdout)} bytes: {trace[-1800:]}')
    summary = dict(passed=False,rows=len(rows),sha256=digest(run.stdout),trace=trace.strip(),differences={},shift_eflags=[])
    for row,original in zip(rows,originals,strict=True):
        offset = row['id']*STRIDE
        packet = run.stdout[offset:offset+STRIDE]
        diff = check(row,original,packet,bool(switch),switch=='HALO2_REFERENCE_MODEL_PRT_HELPERS',
                     summary['shift_eflags'])
        if baseline is not None and switch!='HALO2_REFERENCE_MODEL_PRT_HELPERS':
            previous = baseline[offset:offset+STRIDE]
            counter = 188+4096*len(BASES)
            if packet[:counter]!=previous[:counter] or packet[counter+4:]!=previous[counter+4:]:
                diff['switch_drift'] = True
        if diff:
            summary['differences'][row['name']] = diff
    if switch:
        if trace:
            raise ValueError('Unexpected active channel counts under '+switch)
    else:
        line = re.fullmatch(r'Native phantom channels: calls=(\d+) direct=(\d+) policy=(\d+) inputs=(\d+) writes=(\d+) '
                            r'linear=(\d+) angular=(\d+) defaults=(\d+) stores=(\d+)\n?',trace)
        if not line:
            raise ValueError('Missing channel statistics')
        calls,direct,policy,inputs,writes,linear,angular,defaults,stores=map(int,line.groups())
        expected = sum(r['native'] for r in rows)
        expected_linear = sum(r['entry']==LINEAR and r['mode']=='direct' for r in rows)
        expected_defaults = sum(r['native']*r['disabled'] for r in rows)
        if (calls!=sum(r['units'] for r in rows if r['mode']!='verify') or calls!=direct+policy+inputs+writes
                or expected!=direct or linear!=expected_linear or linear+angular!=direct
                or defaults!=expected_defaults or stores!=4*direct or not min(policy,inputs,writes)):
            raise ValueError(f'Unaccounted channels {trace.strip()} vs {expected},{expected_linear},{expected_defaults}')
    summary['raw_af_differences']=sum(a!=b for _,a,b in summary['shift_eflags'])
    summary['passed']=not summary['differences'] and len(summary['shift_eflags'])==8
    return run.stdout,summary

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe',type=Path,required=True)
    parser.add_argument('--compiler',default='c++')
    parser.add_argument('--count',type=int,default=48)
    parser.add_argument('--sanitizers',action='store_true')
    parser.add_argument('--all-references',action='store_true')
    parser.add_argument('--report',type=Path,required=True)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or not 4<=args.count<=128 or args.count%4:
        parser.error('Use tools/run_test.py and a multiple of four samples from 4 to 128')
    if sha(args.xbe)!=PIN:
        raise ValueError('Expected the English Xbox TU1.5 executable')
    image = Xbe(args.xbe)
    for (start,end),expected in PINS.items():
        if digest(image.read(start,end-start))!=expected:
            raise ValueError(f'Changed original at {start:x}')
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as temp:
        work = Path(temp)
        binary = work/'channels'
        scene = checked_scene()
        (work/'channels.inc').write_text(scene)
        command = [args.compiler,'-std=c++20','-O2','-DHALO2_NATIVE_FRAME_TICK=1','-DNDEBUG',
                   '-fno-fast-math','-ffp-contract=off','-frounding-math','-ffunction-sections',
                   '-fdata-sections','-Wl,--gc-sections','-pthread','-Isrc','-Iinclude','-I'+temp,TEST,*SOURCES,'-o',str(binary)]
        if args.sanitizers:
            command[1:1] = ['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer']
        rows,payload = cases(image,args.count)
        report = dict(passed=False,scratch=temp,command=command,argv=sys.argv,sanitizers=args.sanitizers,
                      source_sha256=sources(),xbe_sha256=PIN,fixture_sha256=digest(payload),scene_body_sha256=digest(scene.encode()),
                      pins={hex(start):expected for (start,end),expected in PINS.items()},modes={},retained_large_artifacts=[])
        args.report.parent.mkdir(exist_ok=True,parents=True)
        def save():
            args.report.write_text(json.dumps(report,indent=1)+'\n')
        save()
        subprocess.run(command,cwd=ROOT,check=True,timeout=240)
        resumes = shift_resumes(rows)
        observed,report['physical'] = physical_original(image,rows+resumes,work,entries=(0xbe610,0x1d8c80,0x1d8d80),
            regions=tuple((base,4096)for base in BASES),
            trace_calls=[dict(entry=at,arguments=0,gp=True,xmm=True) for at in (0x1d8c80,0x1d8d80)],
            trace_extended=True,capture_boundary_x87=True)
        report['shift_resumes'] = compare_resumes(rows,resumes,observed['cases'])
        save()
        flags = ['FRAME_PHANTOM_CHANNELS','MODEL_PRT_HELPERS','FRAME_PHANTOM_VELOCITY','NATIVE_FRAME_TICK']
        if args.all_references:
            flags += ['OBJECT_SUBTREE','VEHICLE_POSE_UPDATE','SOURCE_CALL_WORD_STORES','SMALL_MEMORY_TRANSFERS',
                      'SCALAR_VECTOR_READS','INSTRUCTION_CALLBACKS','LITERAL_INSTRUCTIONS']
        controls = ['HALO2_REFERENCE_'+flag for flag in flags]
        if args.all_references:
            controls += ['HALO2_INSTRUCTION_CENSUS','HALO2_VERIFY_OBJECT_SUBTREE']
        baseline = None
        for switch in ['',*controls]:
            output,summary = exercise(binary,rows,observed['cases'][:len(rows)],payload,switch,baseline)
            report['modes'][switch or 'native']=summary
            if not switch:
                baseline=output
            print(switch or 'native',summary['rows'],summary['trace'],len(summary['differences']),'unexpected differences',
                  summary['raw_af_differences'],'raw SHL AF differences')
            save()
        if report['source_sha256']!=sources() or sha(args.xbe)!=PIN:
            raise ValueError('Channel inputs changed during comparison')
        report['passed'] = all(m['passed'] for m in report['modes'].values())
        save()
        if not report['passed']:
            raise ValueError('Changed original channel results')
if __name__=='__main__':
    main()
