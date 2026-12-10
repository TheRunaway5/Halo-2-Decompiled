#!/usr/bin/env python3
"""Check vehicle contact filter against the pinned rollback and TU1.5 i386."""

import argparse
from collections import Counter
import json
import os
from pathlib import Path
import re
import sys
from unittest.mock import patch

from instrument_native_execution import instrument_translation
import native_vehicle_contact_filter_20f9a0_replacements as binding
import native_vehicle_explicit_calls_replacements as calls
from specialize_native_operands import specialize
from validate_native_vehicle_wheel_offset_20e414 import COMPOSITION, PROVIDER, ROOT, SOURCE, run


ADAPTER = 'src/physics/vehicles/native_tu15_vehicle_contact_filter_20f9a0.hpp'
FIXTURE = 'tests/native_tu15_vehicle_contact_filter_20f9a0_tests.cpp'
DELTA = 0x4900
MATCH_PC, _, MATCH_TARGET = calls.MATCH_CALL
MATCH_ACTUAL = MATCH_PC + DELTA
MATCH_RETURN = MATCH_ACTUAL + 5
MATCH_FLAG = 'HALO2_REFERENCE_VEHICLE_EXPLICIT_CALLS'


def entries():
    return tuple(span[0] for span in binding.SPANS) + (binding.EXTRA_ENTRY, f'{MATCH_PC:x}')


def exports(canonical):
    def wrapper(index, selected):
        exits = binding.SPANS[index][-1]
        stage = (binding.bound_stage(canonical, index) if selected else
                 binding.prepared_reference(canonical, index))
        suffix = ''.join(f'{binding.exit_label(pc)}: return 0x{pc}u;\n' for pc in exits)
        name = 'selected' if selected else 'retained'
        alternate = f'if (entry == 0x{binding.EXTRA_ENTRY}u) goto L{binding.EXTRA_ENTRY};\n' if index == 2 else ''
        fallthrough = exits[-1] if index == 0 else exits[0]
        return (f'static std::uint32_t {name}_{index}(MotionState &s,[[maybe_unused]] std::uint32_t entry) {{\n'
                f'{alternate}{stage}    return 0x{fallthrough}u;\n{suffix}}}\n')

    def dispatch(selected):
        name = 'selected' if selected else 'retained'
        cases = ''.join(f'    case 0x{pc}u: return {name}_{i}(s,entry);\n'
                        for pc, i in zip(entries(), (0, 1, 2, 3, 2, 4), strict=True))
        return (f'static std::uint32_t {name}(MotionState &s,std::uint32_t entry) {{\n'
                f'    switch (entry) {{\n{cases}    default: return 0;\n    }}\n}}\n')

    match = ''
    for name, body in (('retained', calls.prepared_call(*calls.MATCH_CALL, atomic=True)),
                       ('selected', calls.bound_call(*calls.MATCH_CALL))):
        match += (f'static std::uint32_t {name}_4(MotionState &s,[[maybe_unused]] std::uint32_t entry) {{\n'
                  f'{body}\n    return 0x{MATCH_PC+5:x}u;\n}}\n')
    return (''.join(wrapper(i, selected) for i in range(len(binding.SPANS)) for selected in (False, True)) + match
            + dispatch(False) + dispatch(True))


def hardware_compare(binary, count, sites, scratch):
    from oracle_sandbox_first_person_hardware_tu15 import execute
    from validate_native_vehicle_motion_prologue_tu15 import NEW_DEFAULT, Xbe, _Code

    args = [binary, str(count), 'hardware']
    env = dict(os.environ, **{MATCH_FLAG:''})
    rows = json.loads(run(args, scratch, env))
    if rows != json.loads(run(args, scratch, dict(env, **{MATCH_FLAG:'1'}))):
        raise ValueError('Vehicle match call hardware prefix differs under explicit-call rollback')
    port = lambda pc: int(pc, 16) + DELTA
    image = Xbe(NEW_DEFAULT)
    insn = _Code(image,'.text').at(MATCH_ACTUAL)
    if (image.read(MATCH_ACTUAL,5).hex() != 'e85f130200' or insn.mnemonic != 'call'
            or insn.address + insn.size != MATCH_RETURN or insn.operands[0].imm != MATCH_TARGET):
        raise ValueError('Vehicle match call original bytes, target or return changed')

    def abi(fields):
        result = dict(fields)
        result['xmm'] = [''.join(f'{word:08x}' for word in reversed(lane)) for lane in result.pop('xmm_words')]
        return result

    def expected_end(row):
        case = row['id']
        if case >= count:
            return MATCH_ACTUAL if row['mode'] in (1, 2) else MATCH_TARGET
        phase, mode = case // 12 % 5, case % 12
        if phase == 0:
            return 0x20fab0 if mode % 5 in (2, 3) else 0x20f9b5
        if phase in (1, 4):
            return 0x20f91a
        return 0x20fb4c if mode in (0, 7, 8, 9, 10, 11) else 0x20f9b5

    cases = []
    for row in rows:
        finish = expected_end(row)
        if row['exit_entry'] != finish:
            raise ValueError(f'Unexpected native contact filter continuation in case {row["id"]}')
        cases.append(dict(id=row['id'], entry=row['entry'], exit_entry=finish, return_address=row['return_address'],
                          entry_abi=abi(row['entry_abi']), initial_banks=row['initial_banks'], exit={}))
    paired = dict(address_map={}, entries={f'{port(pc):x}':port(pc) for pc in entries()},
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
        # The shape scan ends with TEST AL,AL, whose AF is undefined.
        flags_mask = 0xcc5 if original['entry'] in (0x20fa9d, 0x20fab0) else 0xcd5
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
        raise ValueError(f'TU1.5 fixtures missed contact filter sites: {sorted({port(pc) for pc in sites}-coverage)}')
    if result['original_instruction_patches']:
        raise ValueError('TU1.5 input instructions were modified')
    return dict(passed=True, cases=len(rows), filter_cases=count, match_prefix_cases=len(rows)-count,
                match_before_commit=routes[f'{MATCH_ACTUAL:x}->{MATCH_ACTUAL:x}'],
                match_child_entry=routes[f'{MATCH_ACTUAL:x}->{MATCH_TARGET:x}'],
                match_return=f'{MATCH_RETURN:x}', match_rollback_equal=True,
                continuations=dict(routes), observed_sites=len(coverage),
                ordered_stores=sum(len(case['writes']) for case in result['cases']),
                original_sha256=result['original_sha256'], original_backend=result['oracle_backend'],
                original_instruction_steps=result['single_stepped_original_instructions'])


def qualify(args, scratch, report):
    canonical = (ROOT/SOURCE).read_text()
    alias, meta = specialize(canonical)
    staged = '20f9a0' not in meta.get('native_spatial_owners', [])
    if staged:
        alias, owners = binding.install(canonical, alias)
        if owners != ['20f9a0']:
            raise ValueError('Expected staged 20F9A0 owner')
    if binding.install(canonical, alias) != (alias, ['20f9a0']):
        raise ValueError('Vehicle contact filter production alias differs')
    if re.search(rf'^L_contact_filter_apply_match: {re.escape(calls.bound_call(*calls.MATCH_CALL))}$', alias, re.M) is None:
        raise ValueError('Vehicle filter match does not enter the whole active dispatch gate')
    if meta.get('native_spatial_owners', []).count(f'{MATCH_ACTUAL:x}') != 1:
        raise ValueError('Vehicle match call is absent or duplicated in production metadata')
    adapter = (ROOT/ADAPTER).read_text()
    composition = (ROOT/COMPOSITION).read_text().split('vehicle_sites={{\n',1)[1].split('}};',1)[0]
    remap = re.findall(r'\{0x([0-9a-f]+)u,0x([0-9a-f]+)u\}',composition)
    sites = []
    for index, name in enumerate(('setup','advance','scan','resume')):
        native = re.findall(r'0x([0-9a-f]+)u',adapter.split(f'{name}_sites[]{{',1)[1].split('};',1)[0])
        expected = re.findall(r'instruction_literal\(0x([0-9a-f]+)u\)',binding.prepared_reference(canonical,index))
        mapped = [(pc,f'{int(pc,16)+DELTA:x}') for pc in expected]
        begin = remap.index(mapped[0])
        if native != expected or remap[begin:begin+len(mapped)] != mapped:
            raise ValueError(f'Contact filter production instruction map changed for phase {index}')
        sites.extend(expected)
    match_site = f'{MATCH_PC:x}'
    if remap.count((match_site,f'{MATCH_ACTUAL:x}')) != 1:
        raise ValueError('Vehicle match call remap changed')
    sites.append(match_site)

    report.update(staged=staged, source_sha256=binding.digest(canonical), alias_sha256=binding.digest(alias),
        bound_owner_sha256=binding.digest(binding.OWNER.search(alias)[0]), mapped_sites=len(sites), filter_sites=len(sites)-1,
        mapped_child_calls=[{'pc': f'{int(pc, 16)+DELTA:x}', 'target': target,
            'return': f'{int(resume, 16)+DELTA:x}'} for pc, _, resume, target in binding.CALLS],
        native_header_sha256=binding.digest(adapter), provider_sha256=binding.digest((ROOT/PROVIDER).read_text()),
        binder_sha256=binding.digest(Path(binding.__file__).read_text()),
        call_binder_sha256=binding.digest(Path(calls.__file__).read_text()), fixture_sha256=binding.digest((ROOT/FIXTURE).read_text()),
        profiles={})
    (scratch/'vehicle_contact_filter_original.inc').write_text(exports(canonical))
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
            env = dict(os.environ, **{MATCH_FLAG:''})
            report['profiles'][name] = json.loads(run([binary,str(count),'native'],scratch,env))
        if name=='release' and args.hardware_cases:
            report['hardware'] = hardware_compare(binary,args.hardware_cases,sites,scratch)
    report['passed'] = True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler',default='c++')
    parser.add_argument('--cases',type=int,default=96)
    parser.add_argument('--sanitized-cases',type=int,default=60)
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
