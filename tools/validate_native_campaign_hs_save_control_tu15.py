#!/usr/bin/env python3
"""Compare the native save controls through their unchanged TU1.5 dispatcher."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

from validate_native_campaign_checkpoint_file_publish_tu15 import add_sites, complete_body
from validate_native_hs_save_evaluator_tu15 import (
    BANK, CONTINUATION, DESCRIPTOR, NEW_DEFAULT, NEW_PIN, OBSERVER, OPCODE, ROOT,
    SINK, SYNTAX, TABLE, Xbe, _Code, cases as dispatcher_inputs, digest, packet, physical, prepare, run,
)

REQUEST, PENDING, CLOCK = 0x47C904, 0x556E00, 0x51DF54
BUILTINS = {
    588: (0x459838, 0x2B3990, 4, 1),
    589: (0x459848, 0x2B39D0, 4, 0),
    590: (0x459858, 0x2B39F0, 4, 2),
    591: (0x459868, 0x2B3A30, 4, 3),
    592: (0x459878, 0x2B3A70, 5, None),
    880: (0x45AEF0, 0x2B60B0, 4, 4),
}


def reference(image, scratch):
    prepare(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {}
    code = _Code(image, '.text')
    regions = {PENDING & ~4095}
    for opcode, (descriptor, entry, kind, _) in BUILTINS.items():
        assert image.read(TABLE + opcode*4, 4) == struct.pack('<I', descriptor)
        assert image.read(descriptor, 8) == struct.pack('<HHI', kind, 0, entry)
        add_sites(layout, code, complete_body(code, entry).code.keys())
        regions.update((descriptor & ~4095, (TABLE + opcode*4) & ~4095))
    metadata.write_text(json.dumps(layout))

    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    link = linker.read_text().rstrip()
    with assembly.open('a') as output:
        for n, address in enumerate(sorted(regions)):
            if f'0x{address:x}:' in link:
                continue
            name = f'.save_control_{n}'
            output.write(f'.section {name},"aw"\n.space 4096\n')
            link = link[:-1] + f' {name} 0x{address:x}:{{*({name})}} }}'
    linker.write_text(link + '\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def cases(image):
    reference_inputs = dispatcher_inputs(image)
    seed = next(row for row in reference_inputs if row['name'] == 'records_parent_no_players')
    node = SYNTAX + (seed['id'] % 5)*20
    rows = []
    for opcode, (descriptor, entry, kind, priority) in BUILTINS.items():
        for existing, pending, alias in ((-1, 0, False), (0, 0, True), (1, 0x80, False), (4, 0, False)):
            row = copy.deepcopy(seed)
            blobs = {b['address']: bytearray.fromhex(b['before']) for b in seed['banks']}
            blobs.pop(DESCRIPTOR)
            blobs.pop(TABLE + OPCODE*4)
            for address, data in list(blobs.items()):
                if address < REQUEST+16 and address+len(data) > REQUEST:
                    assert REQUEST <= address and address+len(data) <= REQUEST+16
                    del blobs[address]
            struct.pack_into('<HH', blobs[BANK], node+2-BANK, opcode, kind)
            blobs.update({TABLE+opcode*4: struct.pack('<I', descriptor), descriptor: image.read(descriptor, 8),
                          REQUEST: struct.pack('<iIII', existing, 0x41662438, 0x915a1576, 0xcc542032),
                          PENDING: bytes([pending])})
            if alias:
                blobs[CLOCK] = struct.pack('<I', REQUEST)
            row.update(id=len(rows), name=f'{opcode}_{existing}_{pending}_{alias}', opcode=opcode,
                       gameplay_entry=entry, return_pc=CONTINUATION,
                       expected=int(priority is None and (existing != 0 or pending != 0)),
                       banks=[dict(address=p, before=b.hex()) for p, b in sorted(blobs.items())])
            rows.append(row)
    return rows


def comparisons(original, callers):
    rows = []
    for result, caller in zip(original, callers, strict=True):
        assert result['completed'] and caller['completed'] and result['callee_entry']['instruction'] == result['gameplay_entry']
        assert result['writes'][:len(caller['writes'])] == caller['writes']
        stores = result['writes'][len(caller['writes']):]
        final_result, = (store for store in stores if store['instruction'] == 0x211e5e)
        assert final_result['written'] == struct.pack('<I', result['expected']).hex()
        before = {bank['address']: bank['after'] for bank in caller['banks']}
        after = packet(result)
        rows.append(dict(name=result['name'], opcode=result['opcode'], before=packet(caller),
            expected_gp=after['gp'], expected_eflags=after['eflags'], expected_fp=after['fp'],
            expected_xmm=after['xmm'], stores=stores,
            banks=[dict(address=bank['address'], before=before[bank['address']], after=bank['after'])
                   for bank in result['banks']]))
    return rows


def comparator(checker, scratch):
    code = checker.read_text().replace('#include "halo2/native_campaign_save_projectile_tu15.hpp"',
        '#include "halo2/native_campaign_hs_save_control_tu15.hpp"\n'
        '#include "halo2/native_campaign_hs_boolean_publish_tu15.hpp"')
    start = code.index('        const bool direct =')
    end = code.index('        check(abi.gp', start)
    code = code[:start] + '''        const auto opcode=row.at("opcode").get<std::uint32_t>();
        const auto found=std::ranges::find(native_campaign_hs_save_builtins_tu15,opcode,
            &NativeCampaignHsSaveBuiltinTu15::opcode);
        check(found!=native_campaign_hs_save_builtins_tu15.end(),"native builtin");
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner=[&](auto &child,const auto &call,auto &state,const auto &record) {
            check(call.instruction==found->result_call && call.target==0x211da0u && !call.tail,
                "original result publication call");
            if(opcode==592u)native_campaign_hs_boolean_publish_tu15(child,state,services,record);
            else native_campaign_hs_void_publish_tu15(child,state,services,record);
        };
        native_campaign_hs_save_control_tu15(*found,memory,abi,controls,services,observe);

''' + code[end:]
    code = code.replace('direct ? ~0u : ~0x10u', '~0u')
    code = code.replace('projectile provider/parent comparisons', 'checkpoint HS control comparisons')
    driver = scratch / 'checkpoint-script-controls.cpp'
    driver.write_text(code)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    reference(image, scratch)
    inputs = cases(image)
    callers = [dict(copy.deepcopy(row), return_pc=row['gameplay_entry']) for row in inputs]
    rows = comparisons(physical(scratch, inputs, 'original-checkpoint-controls'),
                       physical(scratch, callers, 'original-checkpoint-control-entry'))
    fixture = scratch / 'checkpoint-script-controls.json'
    fixture.write_text(json.dumps(rows))
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    sources = [ROOT / p for p in ('src/campaign/scripting/native_campaign_hs_save_control_tu15.cpp',
        'src/campaign/scripting/native_campaign_hs_boolean_publish_tu15.cpp',
        'src/campaign/ai/native_campaign_save_request_tu15.cpp')]
    proof = (*sources, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_hs_save_control_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_hs_boolean_publish_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_save_request_tu15.hpp',
        ROOT / 'tools/validate_native_hs_save_evaluator_tu15.py')
    hashes = {str(p.relative_to(ROOT)): digest(p) for p in proof}
    driver = comparator(checker, scratch)
    results = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
             '-I', ROOT / 'include', '-I', ROOT / 'src', driver, *sources, '-o', binary])
        results[compiler] = run([binary, fixture])
        print(results[compiler], flush=True)
    assert hashes == {str(p.relative_to(ROOT)): digest(p) for p in proof}
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(dict(passed=True, original_image_sha256=NEW_PIN,
        dispatcher_returns=len(rows), registered_opcodes=list(BUILTINS), ordered_stores=sum(len(r['stores']) for r in rows),
        native_results=results, source_hashes=hashes, owned_scratch=str(scratch), retained_large_artifacts=[]), indent=2) + '\n')


if __name__ == '__main__':
    main()
