#!/usr/bin/env python3
"""Compare observed scenario placement identity lookup with both original images."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import re
import struct
import sys

from generate_physics_live_support_tu15 import complete_body
from native_model_marker_lookup_replacements import function
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_crt_pow import run
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, RETURN, fixture


SOURCE = 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
KERNEL = 'src/campaign/native_tu15_scenario_placement_identity.hpp'
DRIVER = 'tests/native_tu15_stack_probe_observed_tests.cpp'
PUBLIC = 'source_run_scene_device_constructor_tu15'
IMAGES = {
    'tu15': (0xb9a70, 0x474b90, 0x4ecc20,
             '0db738a637e5e9e0fad73facd1104011a9ebe7a8f79c41bfb25912a58865bdb2',
             (0x29fbbb, 0x29fcca, 0x29fe48, 0x29feb3)),
    'mappack11': (0xb8930, 0x46fad0, 0x4e7920,
                  'af7a07264db2aeeda2125601c03d27ff3e79491f4e76a4376361795a15efbd80',
                  (0x204d3b, 0x29c15b, 0x29c26a, 0x29c3e8, 0x29c453)),
}


def make_case(case, image, call=0):
    entry, descriptors, scenario_root, _, _ = IMAGES[image]
    request = fixture(case, entry, 0, 0)
    request['canonical_entry'] = entry
    sp = request['entry_abi']['gp'][4]
    case_kind = case % 13
    stack_start = sp - 0x70
    scene = 0x01804000
    records = 0x01804800
    descriptor = 0x01802f00
    identity = 0x01801000
    output = 0x01801400 if case & 1 else 0
    stride = (-0x9c if case % 5 == 0 else 0x9c) if case_kind != 12 else 0
    row_first = records + (0x200 if stride < 0 else 0)
    offset = -0x120 if case % 3 == 0 else 0x130
    random_bytes = random.Random(entry + case)
    bank = bytearray(random_bytes.randbytes(0x5000))
    base = 0x01800000

    def put(address, size, value):
        bank[address-base:address-base+size] = (value & ((1 << (size*8))-1)).to_bytes(size,'little')

    unique_id = 0xf4005938
    origin_bsp = 0x9081
    kind = 0xff if case_kind == 11 else 7
    owner = 0 if case_kind in (6, 7, 8, 9) else 1
    if case_kind == 0:
        owner = 2
    if case_kind == 10:
        owner = 0xff
    put(identity, 4, unique_id)
    put(identity+4, 2, origin_bsp)
    put(identity+6, 1, kind)
    put(identity+7, 1, owner)
    put(descriptor+0xa, 2, -1 if case_kind == 1 else offset)
    put(descriptor+0xe, 2, stride)
    put(scene+offset, 4, (0 if case_kind == 2 else -1 if case_kind == 3 else 3))
    put(scene+offset+4, 4, row_first)
    for i in range(3):
        record = row_first + i*stride
        match = i == (0 if case_kind in (4, 6, 7, 11, 12) else 2)
        put(record+0x28, 4, unique_id if match or case_kind in (5, 8, 9) else unique_id^1)
        put(record+0x2c, 2, origin_bsp if match and case_kind != 7 else origin_bsp^1)
        put(record+0x2e, 1, kind if case_kind != 5 else kind^1)
        put(record+0x2f, 1, owner if case_kind != 8 else 1)
    stack = bytearray(random_bytes.randbytes(0x90))
    struct.pack_into('<III', stack, 0x70, RETURN, identity, output)
    if call:
        # The original CALL pushes into the reserved word immediately below
        # the two arguments. Use the actual return PC and stop on return.
        request['entry'] = call
        request['caller'] = True
        request['entry_abi']['gp'][4] = sp + 4
        request['exit_entry'] = call + 5
        struct.pack_into('<I', stack, 0x70, 0x12347373)
    request['initial_banks'] = [
        dict(address=stack_start, hex=stack.hex()),
        dict(address=base, hex=bank.hex()),
        dict(address=descriptors + (kind if kind < 128 else kind-256)*4,
             hex=struct.pack('<I',descriptor).hex()),
        dict(address=scenario_root,hex=struct.pack('<I',scene).hex()),
    ]
    return request


def proof(image, directory):
    image_path, pin, _, _ = PROFILES[image]
    original, descriptors, scenario, byte_pin, calls = IMAGES[image]
    active = Xbe(image_path)
    assert sha256(active.data).hexdigest() == pin
    code = _Code(active, '.text')
    sites = sorted(complete_body(code, original).code)
    assert len(sites) == 95 and sha256(b''.join(code.at(pc).bytes for pc in sites)).hexdigest() == byte_pin
    for call in calls:
        instruction = code.at(call)
        assert instruction.mnemonic == 'call' and instruction.operands[0].imm == original

    def hardware(rows, name, additional=()):
        paired = dict(address_map={}, entries={f'{row["entry"]:x}':row['entry'] for row in rows},
                      instruction_map={f'{pc:x}':pc for pc in sorted((*sites,*additional))})
        return execute(dict(image='1.5' if image=='tu15' else '1.1', cases=rows),paired,directory/name)

    rows = [make_case(case,image) for case in range(104)]
    expected = hardware(rows,'full')
    prefixes = {}
    for case in expected['cases']:
        for pc in case['instructions']:
            if pc not in prefixes:
                prefixes[pc] = dict(rows[case['id']],id=len(prefixes),exit_entry=pc)
    assert set(prefixes)==set(sites)
    prefix_rows = list(prefixes.values())
    original_prefixes = hardware(prefix_rows,'prefixes')
    call_rows = [make_case(index+19,image,call) for index,call in enumerate(calls)]
    original_calls = hardware(call_rows,'call-sites',calls)
    configured_calls = call_rows if image=='tu15' else []
    configured_expected = original_calls['cases'] if image=='tu15' else []
    return rows+prefix_rows+configured_calls,expected['cases']+original_prefixes['cases']+configured_expected,dict(
        original_entry=f'{original:x}', descriptor_table=f'{descriptors:x}', scenario_global=f'{scenario:x}',
        physical_returns=len(rows),prefixes=len(prefixes), original_instructions=95, byte_sha256=byte_pin,
        original_image_sha256=pin, instructions_executed=sum(report['single_stepped_original_instructions']
           for report in (expected,original_prefixes,original_calls)),
        direct_original_callers=[dict(site=f'{call:x}', code=code.at(call).bytes.hex(),
            parent_instructions=len(result['instructions'])-1, stores=len(result['writes']))
            for call,result in zip(calls,original_calls['cases'],strict=True)])


def link(scratch, mode):
    directory=scratch/mode
    directory.mkdir()
    alias=directory/Path(SOURCE).name
    literal=mode=='selected'
    prepare=[sys.executable,'-B','tools/native_object_lookup_production.py','--source',SOURCE,'--output',alias]
    if literal:prepare.append('--specialize')
    run(prepare,timeout=240)
    prepared=alias.read_text()
    receipt=json.loads(alias.with_suffix('.operands.json').read_text())['native_scene_placement_identity_entries']['b9a70']
    public=function(prepared,PUBLIC)
    public=re.sub(r'^case 0x([a-f0-9]+)u:run_[a-f0-9]+\(s\);break;$',
                  lambda match: match[0] if match[1]=='b9a70' else '', public, flags=re.M)
    # Each selected caller runs the authenticated CALL statement from the
    # configured source and stops at its return boundary. The other caller
    # instructions need their own scenario fixture.
    call_routes=[]
    for site in IMAGES['tu15'][4]:
        address=f'0x{site:x}u'
        call,=re.findall(rf'^.*?instruction(?:_literal)?\({address}\).*?run_b9a70\(s\);$',prepared,re.M)
        call_routes.append(f'case {address}: {call} break;')
    public=public.replace('case 0xb9a70u:run_b9a70(s);break;',
                          'case 0xb9a70u:run_b9a70(s);break;\n'+'\n'.join(call_routes),1)
    prefix=prepared[:prepared.index('using WorldState=LiveState;')+len('using WorldState=LiveState;')]
    if not literal:
        resolver,=re.findall(r'^std::uint32_t selected\([^\n]+',prepared,re.M)
        prefix+='\n'+resolver+'\n'
    leaf=function(prepared,'run_b9a70')
    assert leaf.count('native_tu15_scenario_placement_identity::find')==1
    source=directory/'public.cpp'
    source.write_text(prefix+'\n'+leaf+'\n}\n'+public+'\n}\n')
    test_source=Path(DRIVER).read_text()
    at=test_source.index('namespace {\n')
    test_source=test_source[:at]+f'#include "halo2/source_scene_device_constructor_tu15.hpp"\n#include "{KERNEL[4:]}"\n'+test_source[at:]
    start=test_source.index('        if (call.target == 0x3334f0')
    end=test_source.index('    };\n#endif',start)
    test_source=test_source[:start]+'        throw std::runtime_error("Scenario placement leaf has no child");\n'+test_source[end:]
    start=test_source.index('        const auto execute = provider == "campaign_dof_recipe"')
    end=test_source.index('#elif',start)
    tag='true' if literal else 'false'
    test_source=test_source[:start]+f'''
        if constexpr (Image == SourcePhysicsContactImage::TitleUpdate15)
            halo2::{PUBLIC}(memory, row.at("entry"), abi, *abi.floating_point, services, observer);
        else {{
            halo2::native_tu15_scenario_placement_identity::find<{tag}, Image>(state);
            abi = state.save();
        }}
'''+test_source[end:]
    # The MapPack11 leaf has no configured public copy. Capture abort-prefix
    # ABI the same way as the official TU1.5 public entry.
    at=test_source.index('        interrupted = true;')
    test_source=test_source[:at]+'''        if constexpr (Image == SourcePhysicsContactImage::MapPack11) abi = state.save();
'''+test_source[at:]
    old='(!fault && stop != row["return_address"])'
    assert test_source.count(old)==1
    test_source=test_source.replace(old,'(!fault && stop != row["return_address"] && !row.value("caller", false))')
    driver=directory/'driver.cpp'
    driver.write_text(test_source)
    exe=directory/'scenario-placement'
    command=['clang++' if literal else 'g++','-std=c++20','-O2','-fno-fast-math','-ffp-contract=off',
             '-frounding-math','-Isrc','-Iinclude','-Itests','-DHALO2_TEST_CRT_POW_PUBLIC']
    if literal:command+=['-fsanitize=address,undefined','-fno-sanitize-recover=all']
    run([*command,driver,source,'-o',exe],timeout=180)
    return exe,dict(alias_sha256=sha256(alias.read_bytes()).hexdigest(), receipt=receipt,
                    linked_slice_sha256=sha256(source.read_bytes()).hexdigest())


def verify(scratch, binary, image, corpus):
    rows, refs, _ = corpus
    request=scratch/f'{binary.parent.name}-{image}.json'
    request.write_text(json.dumps(rows,separators=(',',':')))
    actual=json.loads(run([binary,image,'scene_device_constructor',request],timeout=140))
    for row, left, right in zip(rows,actual,refs,strict=True):
        label=image,binary.parent.name,row['id'],hex(row['exit_entry'])
        for key in ABI_KEYS:
            if key=='eflags':
                assert (left[key]^right['exit'][key])&~0x10==0,(label,key,left[key],right['exit'][key])
            else:
                assert left[key]==right['exit'][key],(label,key,left[key],right['exit'][key])
        for key in ('instructions','writes','final_banks'):
            assert left[key]==right[key],(label,key)
    return len(rows)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    with ThreadPoolExecutor(4) as workers:
        original={image:workers.submit(proof,image,scratch/image) for image in IMAGES}
        native={mode:workers.submit(link,scratch,mode) for mode in ('raw','selected')}
        corpus={image:result.result() for image,result in original.items()}
        binaries={mode:result.result() for mode,result in native.items()}
    comparisons={image:{mode:verify(scratch,binary,image,samples) for mode,(binary,_) in binaries.items()}
                 for image,samples in corpus.items()}
    report=dict(passed=True,images={image:samples[2] for image,samples in corpus.items()},
                configured={mode:info for mode,(_,info) in binaries.items()},comparisons=comparisons,
                source_hashes={path:sha256(Path(path).read_bytes()).hexdigest() for path in (SOURCE,KERNEL,DRIVER,__file__)},
                owned_scratch=str(scratch),retained_large_artifacts=[],
                scope='TU1.5 exact configured public slice and standalone MapPack11 adapter. Original caller tests '
                      'begin at each authenticated call site. They establish the actual branch target and outgoing ABI, '
                      'with downstream live scenario placement outside this scoped proof.')
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')
    print('Scenario placement lookup comparisons',comparisons,flush=True)


if __name__=='__main__':
    main()
