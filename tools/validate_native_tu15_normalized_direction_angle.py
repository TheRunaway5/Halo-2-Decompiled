#!/usr/bin/env python3
"""Compare the 11F910 native owners with physical TU1.5 at their CRT boundary."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import inspect
import json
import os
from pathlib import Path
import random
import re
import struct
import sys

from native_tu15_normalized_direction_angle_replacements import ENTRY as SYMBOL
from native_model_marker_lookup_replacements import function
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code, _trace
from validate_native_observed_partition_removal import DRIVER
from validate_native_stack_probe_observed_tu15 import compare, run
from validate_native_tu15_crt_divide import PROFILES, RETURN, fixture


ROOT = Path(__file__).resolve().parents[1]
HEADER = 'src/physics/runtime/native_tu15_normalized_direction_angle.hpp'
ENTRY, ACOS = int(SYMBOL,16), 0x32ccd8
PIN = '236adb8efe12c529e24fb9a08332c29fd76f2b54490085dde82f870507e8e60a'
VECTORS = 0x61000000
NEGATIVE, POSITIVE = 0x46a0dc,0x46a0d0
RESULT_STORES = {0x11f986:0x11f989,0x11f9a7:0x11f9aa}
CRT_ENTRIES = (ACOS,0x33210c,0x32ccf5,0x33212f,0x332047,0x332099,0x3320b0,0x332122)
PROVIDERS = {
    'title': ('src/physics/physics_live_support_tu15_generated.cpp','source_run_physics_live_support_tu15',
              ('--bind-live-support-native-entries','--bind-bsp-contact-visit','--bind-tu15-crc32-external-parent')),
    'world': ('src/runtime/source_map_world_support_tu15_generated.cpp','source_run_map_world_support_tu15',
              ('--bind-map-world-crt',)),
}


def cases(image, with_crt=False):
    scenarios = [
        ('equal', (1.,0.,0.), (1.,0.,0.)), ('opposite', (1.,0.,0.), (-1.,0.,0.)),
        ('different_y', (0.,1.,0.), (0.,-1.,0.)), ('different_z', (0.,0.,1.), (0.,0.,-1.)),
        ('orthogonal', (1.,0.,0.), (0.,1.,0.)), ('interior', (-0.25,0.5,0.75), (0.8,0.5,-0.3)),
        ('high_limit', (1.,0.,0.), (3.,0.,0.)), ('low_limit', (1.,0.,0.), (-3.,0.,0.)),
        ('signed_zero', (0.,0.,0.), (-0.,0.,0.)), ('denormal', (1e-43,0.,0.), (0.,1e-42,0.)),
        ('infinite', (float('inf'),1.,0.), (1.,0.,0.)), ('nan', (float('nan'),1.,0.), (1.,0.,0.)),
        ('shared_address', (0.1,0.2,0.3), (0.1,0.2,0.3)),
        ('partial_overlap', (0.1,0.2,0.3), (0.2,0.3,0.4)),
    ]
    rng = random.Random(0x11f910)
    scenarios.extend((f'vary_{n}', *(tuple(rng.uniform(-1.2,1.2) for _ in range(3)) for _ in range(2)))
                     for n in range(8))
    for index,(name,first,second) in enumerate(scenarios):
        for variant in range(4):
            ident = index*4+variant
            row = fixture(ident,ENTRY,0,0)
            abi = row['entry_abi']
            abi['eflags'] &= ~0x400
            abi['mxcsr'] |= (0,0x40,0x8000,0x8040)[variant]
            abi['x87_control_word'] = (0x27f,0x37f,0xa7f,0xe7f)[variant]
            distance = 0 if name == 'shared_address' else 4 if name == 'partial_overlap' else 24
            abi['gp'][0],abi['gp'][1] = VECTORS,VECTORS+distance
            vectors = bytearray(48)
            struct.pack_into('<3f',vectors,0,*first)
            struct.pack_into('<3f',vectors,distance,*second)
            if name == 'nan' and variant in (1,3):
                struct.pack_into('<I',vectors,0,0x7f800333)
            stack = abi['gp'][4]
            banks = [
                (VECTORS,vectors),(stack-128,rng.randbytes(128)+struct.pack('<I',RETURN)),
                (POSITIVE,image.read(POSITIVE,16)),
            ]
            if with_crt:
                # The integrated physical profile selects the original direct
                # control-word restoration, including for qNaN and sNaN.
                banks += [(0x48d4f4,struct.pack('<I',1)),(0x46ec98,image.read(0x46ec98,10))]
            row['initial_banks'] = [dict(address=address,hex=content.hex()) for address,content in banks]
            row.update(canonical_entry=ENTRY,name=f'{name}-{variant}')
            yield row


def callback_controls(image):
    # A service observer can toggle DAZ between the duplicated clamp tests.
    # Subnormal inputs and authored bounds make these dormant edges observable.
    template=next(row for row in cases(image,True) if row['name']=='orthogonal-0')
    for ident,name,vector,lower,upper,enable,disable in (
        (900,'repeat_low',0x80000008,0,0x3f800000,0x11f958,0x11f974),
        (901,'repeat_high',8,0xbf800000,4,0x11f96a,0x11f990),
    ):
        row=json.loads(json.dumps(template))
        row.update(id=ident,name=name,change_daz=dict(enable=enable,disable=disable))
        vector_bank,_,constant_bank,*_=row['initial_banks']
        inputs=bytearray(48)
        struct.pack_into('<I',inputs,0,vector)
        struct.pack_into('<f',inputs,24,1.)
        vector_bank['hex']=inputs.hex()
        constants=bytearray.fromhex(constant_bank['hex'])
        struct.pack_into('<I',constants,0,upper)
        struct.pack_into('<I',constants,NEGATIVE-POSITIVE,lower)
        constant_bank['hex']=constants.hex()
        yield row


def hardware(rows, path, instructions):
    original=execute
    if any('change_daz' in row for row in rows):
        # The generic tracer has no observer policy. Extend its test-only
        # single-step hook in owned scratch without modifying executable bytes.
        tracer=path.with_suffix('.cpp')
        source=(ROOT/'tools/sandbox_first_person_hardware_trace_tu15.cpp').read_text()
        anchor='   if(active_pc==boundary&&'
        assert source.count(anchor)==1
        source=source.replace(anchor,'''   const auto change=limits.value("change_daz",J{});
   if(!change.is_null()&&(active_pc==change.at("enable")||active_pc==change.at("disable"))){
    user_fpregs_struct fp{};request(PTRACE_GETFPREGS,child,nullptr,&fp);
    if(active_pc==change.at("enable"))fp.mxcsr|=0x40u;else fp.mxcsr&=~0x40u;
    request(PTRACE_SETFPREGS,child,nullptr,&fp);
   }
'''+anchor)
        tracer.write_text(source)
        oracle=inspect.getsource(execute)
        anchor="    tracer = ROOT/'tools/sandbox_first_person_hardware_trace_tu15.cpp'"
        assert oracle.count(anchor)==1
        anchor_limits="        if 'unmapped_read_fault' in c:"
        assert anchor_limits in oracle
        oracle=oracle.replace(anchor_limits,"        if 'change_daz' in c: limits[str(c['id'])]['change_daz']=c['change_daz']\n"+
                              anchor_limits,1).replace(anchor,'    tracer = observed_tracer')
        namespace=dict(execute.__globals__,observed_tracer=tracer)
        exec(oracle,namespace)
        original=namespace['execute']
    return original(dict(image='1.5',cases=rows),dict(address_map={},entries={f'{ENTRY:x}':ENTRY},
                    instruction_map={f'{pc:x}':pc for pc in instructions}),path)['cases']


def compiler(owned,mode,sources):
    exe = owned/f'fixture-{mode}'
    driver = owned/'driver.cpp'
    source = (ROOT/DRIVER).read_text()
    anchor = '        position = site;'
    assert source.count(anchor)==1
    writes = '    if (reject_write) memory.denied_write = row["blocked_write"].get<Word>();'
    assert source.count(writes)==1
    driver.write_text(source.replace(writes,writes+'\n    memory.writes_before_denial = row.value("writes_before_denial",0u);').replace(anchor,anchor+'''
        if (row.contains("change_daz")) {
            const auto &change = row["change_daz"];
            if (site == change["enable"]) _mm_setcsr(_mm_getcsr() | 0x40u);
            if (site == change["disable"]) _mm_setcsr(_mm_getcsr() & ~0x40u);
        }'''))
    command=['clang++' if mode=='selected' else 'g++','-std=c++20','-O2','-fno-fast-math','-ffp-contract=off',
             '-frounding-math','-I'+str(ROOT/'include'),'-I'+str(ROOT/'src'),'-I'+str(ROOT/'tests'),
             '-DHALO2_TEST_OBSERVED_BSP_TREE',driver,*sources,'-o',exe]
    if mode == 'selected':
        command.extend(('-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer'))
    run(command,timeout=250)
    return exe


def build(owned,mode):
    callback = 'true' if mode == 'selected' else 'false'
    wrapper = owned/f'fixture-{mode}.cpp'
    wrapper.write_text('''#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_normalized_direction_angle.hpp"

namespace halo2 {
using namespace physics_world_runtime_detail;
void test_run_bsp_sphere_tree(M &memory,SourcePhysicsContactRuntimeAbi &abi,SourcePhysicsContactImage image,
    FP fp,const SourcePhysicsContactRuntimeServices &services,const O &observer) {
    FpScope scope(fp);
    WorldState state{memory,observer,services,image};
    state.load(abi);
    try {
        native_normalized_direction_angle::run<CALLBACK>(state,[](auto &active,std::uint32_t target,std::uint32_t) {
            active.services.instruction(target);
            throw std::logic_error("The physical corpus must stop at CRT entry");
        });
    } catch (...) { abi=state.save(); throw; }
    abi=state.save();
}
}
'''.replace('CALLBACK',callback))
    return compiler(owned,mode,[wrapper])


def export(body, entries):
    cases = re.compile(r'^case 0x([0-9a-f]+)u:run_[0-9a-f]+\(s\);break;$',re.M)
    return cases.sub(lambda match: match[0] if int(match[1],16) in entries else '',body)


def prepare(owned,mode):
    folder = owned/mode
    folder.mkdir()
    prepared = {}
    receipts = {}
    for name,(path,_,flags) in PROVIDERS.items():
        alias=folder/Path(path).name
        options=(*flags,'--without-operand-specialization') if mode=='raw' else flags
        run([sys.executable,'-B',ROOT/'tools/specialize_native_operands.py','--source',ROOT/path,'--output',alias,*options],timeout=350)
        prepared[name]=alias.read_text()
        receipts[name]=dict(alias_sha256=sha256(alias.read_bytes()).hexdigest(),
            binding=json.loads(alias.with_suffix('.operands.json').read_text())['native_normalized_direction_angle_entries'][SYMBOL])
    return prepared,receipts


def linked(owned,mode,provider,prepared):
    folder = owned/f'{mode}-{provider}'
    folder.mkdir()
    # Keep the actual LiveState, helper owners and native CRT definitions.
    # The pinned fixture policy 1 keeps all other CRT call owners unreachable.
    sources=[]
    title=prepared['title']
    scoped=folder/'title.cpp'
    declarations=''.join(f'static void run_{addr:x}(WorldState &);\n' for addr in CRT_ENTRIES)
    required_dependencies = ''.join(f'case 0x{target:x}u: run_{target:x}(s); return;\n' for target in CRT_ENTRIES)
    route = ('static void dispatch(WorldState &s,std::uint32_t target,std::uint32_t site,bool tail) {\n'
             'switch(target) {\n'+required_dependencies+
             'default: s.required(site,target,tail); return;\n}}\n')
    title_entries={ENTRY,ACOS} if provider=='title' else {ACOS}
    title_body=title[:title.index('std::uint32_t selected(')] + declarations + route
    title_body+='\n'.join(function(title,'run_'+f'{entry:x}') for entry in CRT_ENTRIES)
    if provider=='title':
        title_body+='\n'+function(title,'run_'+SYMBOL)
    title_body+='\n}\n'+export(function(title,PROVIDERS['title'][1]),title_entries)+'\n}\n'
    scoped.write_text(title_body)
    sources.append(scoped)
    if provider=='world':
        world=prepared['world']
        scoped=folder/'world.cpp'
        prefix=world[:world.index('std::uint32_t selected(')]
        required='static void dispatch(WorldState &s,std::uint32_t target,std::uint32_t site,bool tail) {s.required(site,target,tail);}\n'
        scoped.write_text(prefix+required+function(world,'run_'+SYMBOL)+'\n}\n'+
                          export(function(world,PROVIDERS['world'][1]),{ENTRY})+'\n}\n')
        sources.append(scoped)
    shim=folder/'public.cpp'
    selected=PROVIDERS[provider][1]
    shim.write_text('''#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_map_world_support_tu15.hpp"
#include "halo2/physics_live_support_tu15.hpp"
namespace halo2 {
using namespace physics_world_runtime_detail;
void test_run_bsp_sphere_tree(M &memory,SourcePhysicsContactRuntimeAbi &abi,SourcePhysicsContactImage,
    FP fp,const SourcePhysicsContactRuntimeServices &services,const O &observer) {
    auto routed = services;
    routed.required_owner = [&](auto &bank,const auto &call,auto &frame,const auto &sink) {
        if (call.target != 0x32ccd8u || call.tail || (call.instruction != 0x11f981u && call.instruction != 0x11f9a2u))
            throw std::runtime_error("Unexpected native angle CRT route");
        source_run_physics_live_support_tu15(bank,call.target,frame,frame.floating_point.value_or(fp),services,sink);
    };
    EXPORT(memory,0x11f910u,abi,fp,routed,observer);
}
}
'''.replace('EXPORT',selected))
    sources.append(shim)
    return compiler(folder,mode,sources)


def verify(owned,executables,with_crt):
    image_path,image_pin,*_ = PROFILES['tu15']
    assert sha256(image_path.read_bytes()).hexdigest() == image_pin
    image = Xbe(image_path)
    decoder = _Code(image,'.text')
    instructions = _trace(decoder,ENTRY,{ENTRY,ACOS}).code.keys()
    assert len(instructions)==50 and sha256(b''.join(decoder.at(i).bytes for i in sorted(instructions))).hexdigest()==PIN
    traced = set(instructions)|{ACOS}
    if with_crt:
        traced.update(pc for address in CRT_ENTRIES for pc in _trace(decoder,address,set(CRT_ENTRIES)).code)
    rows = list(cases(image,with_crt))
    if with_crt:
        rows.extend(callback_controls(image))
    for row in rows:
        if not with_crt and not row['name'].startswith(('equal-','shared_address-')):
            row['exit_entry'] = ACOS
    expected = hardware(rows,owned/'returns',traced)
    prefixes={}
    for row,oracle in zip(rows,expected,strict=True):
        for site in oracle['instructions']:
            if site in instructions or site==ACOS:
                prefixes.setdefault(site,dict(row,id=1000+len(prefixes),exit_entry=site))
    authored = list(prefixes.values())
    prefix_expected = hardware(authored,owned/'prefixes',traced)
    requests = [*rows,*authored]
    expected.extend(prefix_expected)
    if with_crt:
        assert instructions <= prefixes.keys(),[hex(site) for site in instructions-prefixes.keys()]
        for row,want in zip(rows,expected[:len(rows)],strict=True):
            if 'change_daz' not in row:
                requests.append(dict(row,mode='quiet'))
                expected.append(want)
        by_site = dict(zip(prefixes,prefix_expected,strict=True))
        for site,continuation in RESULT_STORES.items():
            before = by_site[site]
            address = before['exit']['gp'][4]
            requests.append(dict(prefixes[site],id=3000+site,blocked_write=address,
                                 writes_before_denial=sum(row['address']==address for row in before['writes'])))
            expected.append(before)
            requests.append(dict(prefixes[continuation],id=4000+site,stop_after_store=site))
            expected.append(by_site[continuation])
    if 0x11f911 in prefixes:
        normal = prefixes[0x11f911]
        gp = normal['entry_abi']['gp']
        blocked = dict(normal,id=2000,blocked_read=gp[1])
        requests.append(blocked)
        expected.append(prefix_expected[authored.index(normal)])
    batch=owned/'batch.json'
    batch.write_text(json.dumps(requests,separators=(',',':')))
    comparisons={}
    for name,binary in executables.items():
        actual=json.loads(run([binary,'tu15','normalized-direction-angle',batch]))
        for request,have,want in zip(requests,actual,expected,strict=True):
            label = name,request['name'],hex(request['exit_entry'])
            blocked = 'blocked_read' in request or 'blocked_write' in request
            stream = want['instructions'] + ([request['exit_entry']] if blocked else [])
            quiet = request.get('mode') == 'quiet'
            if not quiet:
                assert have['instructions'] == stream, (label,have['instructions'],stream)
            compare(have,want,'no-store-observer' if quiet else 'full',label)
        comparisons[name]=len(actual)
    return dict(original_sha256=image_pin,body_sha256=PIN,physical_scripted_entries=len(rows),
                instruction_prefixes=len(prefixes),original_instruction_sites=len(instructions),
                covered_instruction_sites=sorted(hex(i) for i in prefixes),
                comparisons=comparisons,terminal_boundary='Complete returns through CRT policy 1.' if with_crt else
                'Genuine physical CRT entry; no CRT code executed.')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',required=True,type=Path)
    parser.add_argument('--with-crt',action='store_true')
    args=parser.parse_args()
    owned=Path(os.environ['HALO2_TEST_SCRATCH'])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    report=dict(passed=False,owned_scratch=str(owned),retained_large_artifacts=[],
                header_sha256=sha256((ROOT/HEADER).read_bytes()).hexdigest())
    try:
        with ThreadPoolExecutor(4) as pool:
            if args.with_crt:
                preparation={mode:pool.submit(prepare,owned,mode) for mode in ('raw','selected')}
                jobs={}
                report['configured_aliases']={}
                for mode,task in preparation.items():
                    sources,report['configured_aliases'][mode]=task.result()
                    jobs.update({f'{mode}-{owner}':pool.submit(linked,owned,mode,owner,sources) for owner in PROVIDERS})
                executables={key:job.result() for key,job in jobs.items()}
            else:
                jobs={mode:pool.submit(build,owned,mode) for mode in ('raw','selected')}
                executables={mode:job.result() for mode,job in jobs.items()}
        report['physical']=verify(owned,executables,args.with_crt)
        report['passed']=True
    except BaseException as error:
        report['error']=repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
