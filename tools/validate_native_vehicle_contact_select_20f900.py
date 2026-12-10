#!/usr/bin/env python3
"""Check vehicle contact selection against the pinned rollback and TU1.5 i386."""

import argparse
from collections import Counter
import json
import os
from pathlib import Path
import re
import sys
from unittest.mock import patch

from instrument_native_execution import instrument_translation
import native_vehicle_contact_select_20f900_replacements as binding
from specialize_native_operands import specialize
from validate_native_vehicle_wheel_offset_20e414 import COMPOSITION, PROVIDER, ROOT, SOURCE, run


ADAPTER = 'src/physics/vehicles/native_tu15_vehicle_contact_select_20f900.hpp'
FIXTURE = 'tests/native_tu15_vehicle_contact_select_20f900_tests.cpp'
DELTA = 0x4900


def exports(canonical):
    def wrapper(name, stage, selected):
        ingress = ''.join(f'    if (entry==0x{pc}u) goto L{pc};\n' for pc in binding.ENTRIES[1:])
        suffix = ''.join(f'L{pc}: return 0x{pc}u;\n' for pc in binding.EXITS)
        initial = '    std::uint32_t contact_select_entry;\n' if selected else ''
        return (f'static std::uint32_t {name}(MotionState &s,std::uint32_t entry) {{\n{initial}{ingress}{stage}'
                f'    return 0x{binding.FALLTHROUGH}u;\n{suffix}}}\n')
    return (wrapper('retained', binding.prepared_reference(canonical), False) +
            wrapper('selected', binding.bound_stage(canonical), True))


def hardware_compare(binary, count, sites, scratch):
    from oracle_sandbox_first_person_hardware_tu15 import execute

    rows = json.loads(run([binary, str(count), 'hardware'], scratch))
    port = lambda pc: int(pc, 16) + DELTA

    def abi(fields):
        result = dict(fields)
        result['xmm'] = [''.join(f'{word:08x}' for word in reversed(lane)) for lane in result.pop('xmm_words')]
        return result

    def expected_end(case):
        route, mode = case // 8 % 3, case % 8
        if route == 0 and mode in (0, 6):
            return 0x20ea90
        if mode in (0, 1, 2) or (route == 2 and mode == 3):
            return 0x20fb5b
        if mode in (4, 7):
            return 0x20f9a0
        return 0x20fa93

    cases = []
    for row in rows:
        finish = expected_end(row['id'])
        if row['exit_entry'] != finish:
            raise ValueError(f'Unexpected native contact selection continuation in case {row["id"]}')
        cases.append(dict(id=row['id'], entry=row['entry'], exit_entry=finish, return_address=row['return_address'],
                          entry_abi=abi(row['entry_abi']), initial_banks=row['initial_banks'], exit={}))
    paired = dict(address_map={}, entries={f'{port(pc):x}':port(pc) for pc in binding.ENTRIES},
                  instruction_map={f'{port(pc):x}':port(pc) for pc in sites})
    with (scratch/'original-i386.log').open('w+') as log:
        stdout = os.dup(1)
        try:
            sys.stdout.flush()
            os.dup2(log.fileno(), 1)
            result = execute(dict(image='1.5', cases=cases), paired, scratch/'original-i386')
        except BaseException:
            log.seek(0)
            print(log.read()[-5000:], file=sys.stderr)
            raise
        finally:
            os.dup2(stdout, 1)
            os.close(stdout)
    coverage, routes = set(), Counter()
    for original, native in zip(result['cases'], rows, strict=True):
        expected = abi(native['exit'])
        actual = dict(original['exit'], fs_base=expected['fs_base'])
        # TEST DL/BL determines the selector exits and leaves AF undefined.
        flags_mask = 0xcc5 if original['exit_entry'] in (0x20fa93, 0x20f9a0) else 0xcd5
        actual['eflags'] &= flags_mask
        expected['eflags'] &= flags_mask
        difference = {key:(actual[key],value) for key,value in expected.items() if actual[key]!=value}
        if difference:
            raise ValueError(f'TU1.5 case {original["id"]} ABI differs: {difference}')
        if original['writes'] != native['native_writes'] or original['final_banks'] != native['final_banks']:
            raise ValueError(f'TU1.5 case {original["id"]} changed ordered stores or memory banks')
        coverage.update(original['instructions'])
        routes[f'{original["entry"]:x}->{original["exit_entry"]:x}'] += 1
    if coverage != {port(pc) for pc in sites}:
        raise ValueError(f'TU1.5 fixtures missed contact selection sites: {sorted({port(pc) for pc in sites}-coverage)}')
    if result['original_instruction_patches']:
        raise ValueError('TU1.5 input instructions were modified')
    return dict(passed=True, cases=count, continuations=dict(routes), observed_sites=len(coverage),
                ordered_stores=sum(len(case['writes']) for case in result['cases']),
                original_sha256=result['original_sha256'], original_backend=result['oracle_backend'],
                original_instruction_steps=result['single_stepped_original_instructions'])


def qualify(args, scratch, report):
    canonical = (ROOT/SOURCE).read_text()
    alias, meta = specialize(canonical)
    staged = '20f900' not in meta.get('native_spatial_owners', [])
    if staged:
        alias, owners = binding.install(canonical, alias)
        if owners != ['20f900']:
            raise ValueError('Expected staged 20F900 owner')
    if binding.install(canonical, alias) != (alias, ['20f900']):
        raise ValueError('Vehicle contact selection production alias differs')
    sites = re.findall(r'instruction_literal\(0x([0-9a-f]+)u\)', binding.prepared_reference(canonical))
    adapter = (ROOT/ADAPTER).read_text()
    authored = re.findall(r'0x([0-9a-f]+)u', adapter.split('sites[]{', 1)[1].split('};', 1)[0])
    composition = (ROOT/COMPOSITION).read_text().split('vehicle_sites={{\n', 1)[1].split('}};', 1)[0]
    remap = re.findall(r'\{0x([0-9a-f]+)u,0x([0-9a-f]+)u\}', composition)
    expected = [(pc,f'{int(pc,16)+DELTA:x}') for pc in sites]
    start = remap.index(expected[0])
    if authored != sites or remap[start:start+len(sites)] != expected:
        raise ValueError('Contact selection production instruction remap changed')
    for pc in (*binding.EXITS, binding.FALLTHROUGH):
        if (pc, f'{int(pc,16)+DELTA:x}') not in remap:
            raise ValueError(f'Contact selection successor {pc} is not mapped')

    report.update(staged=staged, source_sha256=binding.digest(canonical), alias_sha256=binding.digest(alias),
        bound_owner_sha256=binding.digest(binding.OWNER.search(alias)[0]), mapped_sites=len(sites),
        native_header_sha256=binding.digest(adapter), provider_sha256=binding.digest((ROOT/PROVIDER).read_text()), profiles={})
    (scratch/'vehicle_contact_select_original.inc').write_text(exports(canonical))
    flags = ['-std=c++20','-O2','-g0','-fno-fast-math','-ffp-contract=off','-frounding-math',
             *(f'-I{path}' for path in (ROOT/'include',ROOT/'src',ROOT/'tests',scratch))]
    if args.full_syntax:
        def compose(text):
            return (alias, meta) if text == canonical else specialize(text)

        if staged:
            with patch('specialize_native_operands.specialize', compose):
                accounted, manifest, _ = instrument_translation(alias,canonical,SOURCE,ROOT)
        else:
            accounted, manifest, _ = instrument_translation(alias,canonical,SOURCE,ROOT)
        owner, = (row for row in manifest['functions'] if row['symbol']=='209a50')
        if owner['literal_sites'] != 1452 or owner['dynamic_instruction_forwarders']:
            raise ValueError('Vehicle source accounting identity changed')
        for name, text in (('ordinary',alias),('accounted',accounted)):
            source = scratch/f'{name}.cpp'
            source.write_text(text)
            run([args.compiler,*flags,'-fsyntax-only',source],scratch)
        report['full_production_syntax'] = True
        report['accounted_alias_sha256'] = binding.digest(accounted)
    for name, count in (('release',args.cases),('sanitized',args.sanitized_cases)):
        if not count and not (name=='release' and args.hardware_cases):
            continue
        extra = [] if name=='release' else ['-O1','-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-pie','-no-pie']
        binary = scratch/name
        run([args.compiler,*flags,*extra,ROOT/FIXTURE,'-o',binary],scratch)
        if count:
            report['profiles'][name] = json.loads(run([binary,str(count),'native'],scratch))
        if name=='release' and args.hardware_cases:
            report['hardware'] = hardware_compare(binary,args.hardware_cases,sites,scratch)
    report['passed'] = True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler',default='c++')
    parser.add_argument('--cases',type=int,default=96)
    parser.add_argument('--sanitized-cases',type=int,default=48)
    parser.add_argument('--hardware-cases',type=int,default=0)
    parser.add_argument('--full-syntax',action='store_true')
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
