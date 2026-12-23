#!/usr/bin/env python3
"""Compare the three LiveSupport inverse callers and MapWorldSupport with the English TU1.5 instructions."""
import argparse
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
from native_affine_inverse_replacements import authenticate
from native_frame_misc_replacements import admitted
import native_object_motion_tail_replacements as motion
from research_mp_sandbox_update_functions import Xbe

TEST = 'tests/native_tu15_frame_inverse_tests.cpp'
MAPPED = 'src/runtime/source_map_world_support_tu15_generated.cpp'
SUPPORT = 'src/physics/physics_live_support_tu15_generated.cpp'
WORLD = 'src/physics/physics_live_world_tu15.cpp'
PINS = {
    (0x1dc357,0x1dc367): '5a7a092293bd08abe0d79e7829a7b91d2c83d15c5dfc231e7d99a61db46e8ad8',
    (0x1e13e9,0x1e13f2): '12fb4248ff1b9ca5a8802ab3569767605b7712587ee3e72af25e8c4824eb6262',
    (0x1e1403,0x1e1416): 'eee4d6ac0ac0329f5cef34fedb35c62696fc4a2b3316a447b5cba19c75989c78',
    (0x144090,0x1441bb): 'ea092cc83b80165237596e9af9e5701478cd25ad55f8e79c37192c81789cb852',
}
STACK, DATA, GLOBALS = 0x600fe000, 0x61000000, 0x46a000
TOP = STACK + 0x800
BASES = STACK, DATA, GLOBALS
COMPONENT, TARGET, NODE = 0x1dc357,0x1e13e9,0x1e1403
SITES = {COMPONENT:0x1dc362,TARGET:0x1e13ed,NODE:0x1e1411}
OFFSETS = {COMPONENT:0x40,TARGET:0x10,NODE:0x44}
MODES = ('direct','alias','record','guard','observer','after','missing','readonly','bounds','watched',
         'serial','trace','nested','changed','shadow','verify','split','wrong_owner','placement',
         'wrong_component','wrong_frame','short_lease','reset','unsealed','stale','short_frame')
SPECIAL = (0x40000000,0x3f800000,0,0x80000000,1,0x80000001,0x7f800000,0xff800000,
           0x7f801234,0xffc05678,0x7fc09876,0xff800321,0x7f7fffff,0xff7fffff,0xbf800000,0x00800000,
           0x007fffff,0x807fffff,0x3f800001,0x3f7fffff)
STRIDE = 188 + 4096*len(BASES) + 20 + 15*16
STORES = ((0x1440e2,0),(0x1440fd,4),(0x144108,20),(0x14410e,36),(0x144119,8),(0x14411e,16),
          (0x14412d,28),(0x144142,12),(0x14415c,40),(0x144165,32),(0x144181,44),(0x144194,24),
          (0x1441a9,48))

def digest(data):
    return hashlib.sha256(data).hexdigest()


def sources():
    files = fingerprints(f'#include "{Path(TEST).name}"\n', __file__)
    for path in (WORLD, MAPPED, SUPPORT, 'tools/native_object_motion_tail_replacements.py',
                 'tools/native_frame_misc_replacements.py','tools/native_affine_inverse_replacements.py',
                 'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
                 'tools/oracle_native_campaign_screen_lifecycle_tu15.py', 'tools/research_mp_sandbox_update_functions.py'):
        files[path] = sha(ROOT/path)
    return files


def checked_owner():
    source = (ROOT/SUPPORT).read_text()
    world = (ROOT/WORLD).read_text()
    for line in ('#include "physics/runtime/native_tu15_frame_inverse_scope.hpp"',
                 'std::optional<native_frame_inverse::Scope<Impl>> display_inverses;',
                 'display_inverses.emplace(effect_frame_owner(),owner,*this);',
                 'const native_frame_inverse::Scope<Impl> inverses(frame,active,*this,',
                 'native_frame_inverse::Placement{lease,journal,child.gp[4],move->row});',
                 'std::optional<native_frame_inverse::Scope<Impl>> frame_inverses;',
                 'frame_inverses.emplace(frame_owner, services(), *this);'):
        if world.count(line)!=1:
            raise ValueError(f'Changed inverse installation {line}')
    match,_,mode,_ = authenticate((ROOT/MAPPED).read_text())
    if mode!='actual' or '1dc270' not in motion.install(source,source)[1] or not admitted(source,'1e1390'):
        raise ValueError('Changed LiveSupport or MapWorldSupport inverse binding')
    return match[0]+'\n'


def cases(image, count):
    rows, payload = [],bytearray()
    decoder = capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
    decoder.detail = True

    def add(entry,sample,mode='direct', *, alias='', stop=0, gap=0, trigger=0, attempted=0):
        rng = random.Random(0x144090+entry+sample)
        banks = {base:bytearray(rng.randbytes(4096)) for base in BASES}
        def put(at,value):
            struct.pack_into('<I',banks[at&~4095],at&4095,value)
        out = TOP+OFFSETS[entry]
        src = TOP+0xdc if entry==COMPONENT else DATA+0x100+sample%16
        if alias=='output':src = out
        if alias=='destructive':src = out-4
        if alias=='return':src = TOP-4
        if alias=='saved':src = TOP-8
        if alias=='adjacent':src = out+52
        put(0x46a0d0,0x3f800000)
        if sample<len(SPECIAL):
            put(src,SPECIAL[sample])
            for j in range(1,13):
                put(src+4*j,rng.choice(SPECIAL) if sample>=4 else 0x3d020305+j*19493)
        else:
            struct.pack_into('<13f',banks[src&~4095],src&4095,1.0 if sample%2 else rng.uniform(-3.,3.),
                             *(rng.uniform(-70.,70.) for _ in range(12)))
        if alias=='overflow':
            src = 0xfffffff0
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[4]=TOP
        eflags=0x202 | rng.getrandbits(12)&0x8d5
        if entry==TARGET:
            gp[1]=src
        elif entry==NODE:
            gp[6]=1 if stop else rng.getrandbits(32)
            gp[3]=(src-gp[6]*52)&0xffffffff
            # Successful routes vary index and incoming flags. At interrupted
            # IMUL prefixes use the exact observed EFLAGS for ESI=1.
            if stop:eflags=0x202
        xmm = [[rng.getrandbits(32) for _ in range(4)] for _ in range(8)]
        fp = [(0x7f,0x27f,0x37f)[sample%3]|((sample%4)<<10),
              0x4100|((sample&1)<<9)|(sample&63),
              0x1f80|(((sample//4)%4)<<13)|((0,0x40,0x8000,0x8040)[(sample//16)%4])|(sample&63)]
        head = struct.unpack_from('<3I',banks[STACK],TOP-STACK)
        end = SITES[entry]+5
        if stop:
            end = stop
            if mode=='after':
                op = next(decoder.disasm(image.read(stop,15),stop))
                end = op.operands[0].imm if op.mnemonic=='call' else stop+op.size
        direct = int(mode in ('direct','placement','short_lease'))
        name = f'{entry:x}-{sample}-{mode}-{alias}-{stop:x}-{gap:x}'
        rows.append(dict(id=len(rows),name=name,entry=entry,gp=gp,eflags=eflags,xmm=xmm,
                         before_fp=fp,live_x87=[],return_pc=head[0],matrix=head[1],source=head[2],
                         stop_pc=end,stop_before_entries=[],stop=stop,trigger=trigger,mode=mode,
                         sample=sample,alias=alias,native=direct,output=out,input=src,attempted=attempted,
                         banks=[dict(address=k,before=v.hex()) for k,v in banks.items()],max_steps=140))
        payload.extend(struct.pack('<50I',entry,MODES.index(mode),stop,gap,trigger,0,
                                   *gp,eflags,*fp,*sum(xmm,[])))
        for bank in banks.values():
            payload.extend(bank)

    for sample in range(count):
        for entry in SITES:
            add(entry,sample)
            add(entry,sample,'record')
        add(COMPONENT,sample,'placement')
    for entry,site in SITES.items():
        src = TOP+0xdc if entry==COMPONENT else DATA+0x100
        out = TOP+OFFSETS[entry]
        if entry!=COMPONENT:
            for alias in ('output','destructive','return','saved'):
                add(entry,0,'alias',alias=alias)
            add(entry,0,alias='adjacent')
            add(entry,0,'missing',alias='overflow',stop=0x144090)
        for mode in ('bounds','watched','serial','trace','nested','changed','shadow','verify','wrong_owner',
                     'reset','unsealed','stale'):
            add(entry,0,mode)
        if entry==COMPONENT:
            for mode in ('wrong_component','wrong_frame','short_lease','short_frame'):
                add(entry,0,mode)
        add(entry,0,'split',gap=src+18)
        add(entry,0,'split',gap=0x46a0d1)
        # The original never reads one on the zero path. A preflight may
        # decline this missing input but cannot fault while inspecting it.
        add(entry,2,'missing',gap=0x46a0d1)
        writes = [(site,TOP-4),(0x144097,TOP-8)]+[(pc,out+k) for pc,k in STORES]
        for j,(pc,at) in enumerate(writes):
            for mode in ('guard','observer','after'):
                add(entry,0,mode,stop=pc,trigger=j+1,attempted=at)
            for mode in ('missing','readonly'):
                add(entry,0,mode,stop=pc,gap=at+3)
        for k,pc in ((0,0x144090),(40,0x1440bd),(44,0x1440c5),(48,0x1440ca),(4,0x1440fa),
                     (20,0x144100),(36,0x14410b),(16,0x144111),(8,0x144116),(28,0x144121),
                     (12,0x144126),(32,0x144147),(24,0x14414c)):
            add(entry,0,'missing',gap=src+k+3,stop=pc)
        add(entry,0,'missing',gap=0x46a0d1,stop=0x1440ab)
        for sample,pc in ((2,0x1441b7),(1,0x1440f6)):
            for mode in ('guard','observer'):
                add(entry,sample,mode,stop=pc,trigger=3,attempted=out)
    return rows,payload


def check(row, original, packet, reference, monitor, uncursored):
    mode, stop = row['mode'], row['stop']
    if not original['completed'] or original['id'] != row['id'] or not original['live_x87_unchanged'] or original['boundary_x87']:
        raise ValueError('Invalid original inverse continuation')
    h = struct.unpack_from('<47I',packet)
    pc,serial,depth = h[:3]
    errors = {}
    def compare(key,actual,expected):
        if actual!=expected:
            errors[key] = [actual,expected]
    compare('original endpoint',original['stopped_at'],row['stop_pc'])
    compare('depth',depth,0)
    compare('gp',list(h[3:11]),original['boundary_gp'])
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
            raise ValueError(f'{row["name"]} changed inverse store width or location')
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
    elif monitor and not reference and row['native']:
        compare('recorded',recorded,15)
        wanted = b''.join(bytes(4)+event[4:] for event in events)
        if recorded!=15 or packet[pos+20:pos+20+16*recorded]!=wanted:
            errors['direct_order'] = True
    else:
        compare('recorded',recorded,0)
    if mode in ('guard','observer'):
        compare('watches',attempts,row['trigger'] or len(events))
        if stop:
            compare('attempted',attempted,row['attempted'])
    else:
        compare('watches',attempts,0)
    site = SITES[row['entry']]
    compare('checked',children,int(stop!=site)-int(not reference and row['native']))
    if not stop:
        compare('targets',[call['entry'] for call in original['calls']],[0x144090])
        compare('stores',len(original['writes']),15)
        for call in original['calls']:
            gp=call['gp']
            if call['arguments'] or gp[4]!=TOP-4 or gp[0]!=row['output'] or gp[1]!=row['input']:
                raise ValueError(f'{row["name"]} wrong original arguments')
    # An uncursored census explicitly suppresses 144090's last-PC report.
    # The replaced callback is the sole fixture without a literal cursor.
    expected = stop or (0x1441ba if 0x1441b7 in original['executed_sites'] else 0x1441af)
    compare('pc',pc,site if uncursored else expected)
    return errors


def exercise(binary, rows, originals, payload, switch, monitor, baseline=None):
    env = {k:v for k,v in os.environ.items()if not k.startswith('HALO2_') or k=='HALO2_TEST_SCRATCH'}
    env['HALO2_NATIVE_FRAME_TICK_STATS']='1'
    if switch:
        env[switch]='1'
    run = subprocess.run([str(binary)],input=payload,capture_output=True,env=env,timeout=120)
    trace = run.stderr.decode()
    if run.returncode or len(run.stdout)!=STRIDE*len(rows):
        raise ValueError(f'Native inverse process {switch} exit {run.returncode}, {len(run.stdout)} bytes: {trace[-1800:]}')
    summary = dict(passed=False,rows=len(rows),sha256=digest(run.stdout),trace=trace.strip(),differences={})
    for row,original in zip(rows,originals,strict=True):
        offset = row['id']*STRIDE
        packet = run.stdout[offset:offset+STRIDE]
        uncursored = switch=='HALO2_CENSUS_NATIVE_BRIDGES' and row['mode']=='changed'
        diff = check(row,original,packet,bool(switch),monitor,uncursored)
        if baseline is not None:
            previous = baseline[offset:offset+STRIDE]
            counter = 188+4096*len(BASES)
            metadata = slice(counter+8,counter+20) if row['native'] and monitor else slice(counter+4,None)
            begin = 4 if uncursored else 0
            if packet[begin:counter]!=previous[begin:counter] or packet[metadata]!=previous[metadata]:
                diff['switch_drift'] = True
        if diff:
            summary['differences'][row['name']] = diff
    if switch:
        if trace:
            raise ValueError('Unexpected active inverse counts under '+switch)
    else:
        line = re.fullmatch(r'Native frame inverses: calls=(\d+) direct=(\d+) policy=(\d+) inputs=(\d+) writes=(\d+) '
                            r'components=(\d+) targets=(\d+) nodes=(\d+) presented=(\d+) cleared=(\d+) stores=(\d+)\n?',trace)
        if not line:
            raise ValueError('Missing inverse statistics')
        calls,direct,policy,inputs,writes,components,targets,nodes,presented,cleared,stores=map(int,line.groups())
        expected = sum(r['native'] for r in rows)
        expected_sites = [sum(r['native'] for r in rows if r['entry']==entry)for entry in SITES]
        clear = sum(r['native'] for r,o in zip(rows,originals) if 0x1441b7 in o['executed_sites'])
        if (calls!=sum(r['mode'] not in ('verify','nested') for r in rows) or calls!=direct+policy+inputs+writes
                or expected!=direct or [components,targets,nodes]!=expected_sites or presented!=sum(
                     r['mode'] in ('placement','short_lease') for r in rows)
                or clear!=cleared or stores!=15*direct or not min(policy,inputs,writes)):
            raise ValueError(f'Unaccounted inverse {trace.strip()} vs {expected},{expected_sites},{clear}')
    summary['uncursored_pcs'] = [hex(SITES[r['entry']])for r in rows
                               if switch=='HALO2_CENSUS_NATIVE_BRIDGES' and r['mode']=='changed']
    summary['direct_writes_traced']=sum(r['native'] for r in rows)*15 if monitor and not switch else 0
    summary['passed']=not summary['differences']
    return run.stdout,summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe',type=Path,required=True)
    parser.add_argument('--compiler',default='c++')
    parser.add_argument('--count',type=int,default=32)
    parser.add_argument('--sanitizers',action='store_true')
    parser.add_argument('--scope-controls',action='store_true')
    parser.add_argument('--literal',action='store_true',
                        help='Also diagnose raw translated 144090. Its interrupted 144097 PUSH differs on build 63.')
    parser.add_argument('--trace-direct',action='store_true')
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
        binary = work/'inverses'
        scene = checked_owner()
        (work/'inverses.inc').write_text(scene)
        command = [args.compiler,'-std=c++20','-O2','-DHALO2_NATIVE_FRAME_TICK=1','-DNDEBUG',
                   '-fno-fast-math','-ffp-contract=off','-frounding-math','-ffunction-sections',
                   '-fdata-sections','-Wl,--gc-sections','-pthread','-Isrc','-Iinclude','-I'+temp,TEST,*SOURCES,'-o',str(binary)]
        if args.sanitizers:
            command[1:1] = ['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer']
        if args.trace_direct:
            command[1:1] = ['-DHALO2_INVERSE_TRACE','-fno-builtin-memmove','-Wl,--wrap=memmove']
        rows,payload = cases(image,args.count)
        report = dict(passed=False,scratch=temp,command=command,argv=sys.argv,sanitizers=args.sanitizers,trace_direct=args.trace_direct,
                      interrupted=sum(bool(r['stop'])for r in rows),
                      source_sha256=sources(),xbe_sha256=PIN,fixture_sha256=digest(payload),mapped_body_sha256=digest(scene.encode()),
                      pins={hex(start):expected for (start,end),expected in PINS.items()},modes={},retained_large_artifacts=[])
        args.report.parent.mkdir(exist_ok=True,parents=True)
        def save():
            args.report.write_text(json.dumps(report,indent=1)+'\n')
        save()
        subprocess.run(command,cwd=ROOT,check=True,timeout=240)
        observed,report['physical'] = physical_original(image,rows,work,entries=(0x1dc270,0x1e1390,0x144090),
            regions=tuple((base,4096)for base in BASES),
            trace_calls=[dict(entry=0x144090,arguments=0,gp=True,xmm=True)],
            trace_extended=True,capture_boundary_x87=True)
        save()
        flags = ['FRAME_INVERSE','FRAME_CAMERA_INPUTS','NATIVE_FRAME_TICK']
        if args.scope_controls:
            flags += ['NODE_CHAIN','OBJECT_MOTION_TAIL','SMALL_MEMORY_TRANSFERS','MATRIX_INPUTS',
                      'SCALAR_VECTOR_READS','SCALAR_STACK_POPS','SOURCE_CALL_WORD_STORES','WRITE_DISPATCH',
                      'FRAME_GATHER','FRAME_WORDS','SCOPED_ACCESS','EMPTY_FP_TRANSFER','VEHICLE_TRANSFORMS',
                      'VEHICLE_MOTION_UPDATES','INSTRUCTION_CALLBACKS','LITERAL_INSTRUCTIONS','FRAME_CAMERA_PRODUCT',
                      'BASIS_MATRIX','FIRST_PERSON_MODEL_PREPARATION','FIRST_PERSON_UNIT','FRAME_FIRST_PERSON_MODELS']
        controls = ['HALO2_REFERENCE_'+flag for flag in flags]
        if args.scope_controls:
            controls += ['HALO2_INSTRUCTION_CENSUS','HALO2_VERIFY_OBJECT_MOTION_TAIL','HALO2_VERIFY_NODE_CHAIN',
                         'HALO2_CENSUS_NATIVE_BRIDGES','HALO2_LIVE_DISPATCH_STATS','HALO2_VERIFY_BASIS_MATRIX',
                         'HALO2_VERIFY_FIRST_PERSON_MODEL_PREPARATION','HALO2_VERIFY_FIRST_PERSON_UNIT']
        if args.literal:
            controls.append('HALO2_REFERENCE_AFFINE_INVERSE')
        baseline = None
        for switch in ['',*controls]:
            output,summary = exercise(binary,rows,observed['cases'][:len(rows)],payload,switch,args.trace_direct,baseline)
            report['modes'][switch or 'native']=summary
            if not switch:
                baseline=output
            print(switch or 'native',summary['rows'],summary['trace'],len(summary['differences']),'differences')
            save()
        if report['source_sha256']!=sources() or sha(args.xbe)!=PIN:
            raise ValueError('Channel inputs changed during comparison')
        report['passed'] = all(m['passed'] for m in report['modes'].values())
        save()
        if not report['passed']:
            raise ValueError('Changed original inverse results')
if __name__=='__main__':
    main()
