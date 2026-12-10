#!/usr/bin/env python3
"""Qualify the native vehicle descriptor decrement against its pinned source and TU1.5 i386."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import re
from unittest.mock import patch

from instrument_native_execution import instrument_translation
import native_vehicle_descriptor_result_20f9fd_replacements as neighbor
import native_vehicle_descriptor_decrement_20fa84_replacements as binding
from specialize_native_operands import specialize
from validate_native_vehicle_wheel_offset_20e414 import COMPOSITION, PROVIDER, ROOT, SOURCE, run


HEADER = 'src/physics/vehicles/native_tu15_vehicle_descriptor_decrement_20fa84.hpp'
FIXTURE = 'tests/native_tu15_vehicle_descriptor_decrement_20fa84_tests.cpp'
DELTA = 0x4900
ENTRY, REREAD, BRANCH = 0x20fa84, 0x20fa88, 0x20fa8d
RETRY, ADVANCE, CHILD_CALL, CHILD_TARGET = 0x20f9c0, 0x20fa93, 0x20fa7f, 0x22fea0
PHYSICAL_PIN = '7791c2e2d3170cdbec5dc0e247cb4f378b62d2b0973630a87b5b42a7c68bd088'
REFERENCE = 'HALO2_REFERENCE_VEHICLE_DESCRIPTOR_DECREMENT_20FA84'
PHASES = (None,('before_read',0,ENTRY),('before_write',0,ENTRY),('after_write',0,ENTRY),('before_read',1,REREAD))
ARITHMETIC_FLAGS = 0x8d5


def exports(canonical):
    def wrapper(name,stage):
        return (f'static std::uint32_t {name}(MotionState &s) {{\n{stage}'
                f'L{binding.ADVANCE}: return 0x{binding.ADVANCE}u;\n'
                f'L{binding.RETRY}: return 0x{binding.RETRY}u;\n}}\n')

    return (wrapper('retained',binding.retained_reference(binding.prepared_reference(canonical)))
            + wrapper('selected',binding.bound_stage(canonical)))


def hardware(binary,count,mapped,scratch):
    from capstone.x86_const import X86_OP_IMM
    from validate_native_tu15_prt_helpers import physical_original
    from validate_native_vehicle_motion_prologue_tu15 import NEW_DEFAULT, NEW_PIN, Xbe, _Code, complete_body

    image = Xbe(NEW_DEFAULT)
    if sha256(image.data).hexdigest()!=NEW_PIN or sha256(image.read(ENTRY,ADVANCE-ENTRY)).hexdigest()!=PHYSICAL_PIN:
        raise ValueError('Vehicle descriptor decrement original input or code changed')
    code = _Code(image,'.text')
    for pc, following in zip(mapped,[*mapped[1:],ADVANCE],strict=True):
        statement = code.at(pc)
        if statement.address!=pc or pc+statement.size!=following:
            raise ValueError(f'Vehicle descriptor decrement original instruction changed at {pc:x}')
    call = code.at(CHILD_CALL)
    branch = code.at(BRANCH)
    if (call.mnemonic!='call' or call.operands[0].imm!=CHILD_TARGET or CHILD_CALL+call.size!=ENTRY
            or branch.mnemonic!='jg' or branch.operands[0].imm!=RETRY):
        raise ValueError('Vehicle descriptor decrement original child or loop target changed')
    scanned = [code.at(pc) for pc in complete_body(code,0x20e350).code if pc not in mapped]
    incoming = {(insn.address,insn.operands[0].imm) for insn in scanned if insn.mnemonic.startswith('j')
                and insn.operands[0].type==X86_OP_IMM and insn.operands[0].imm in mapped}
    if incoming!={(0x20f9c9,ENTRY),(0x20f9e2,ENTRY)}:
        raise ValueError('Vehicle descriptor decrement original incoming branches changed')

    cases = json.loads(run([binary,str(count),'hardware'],scratch,dict(os.environ,**{REFERENCE:''})))
    regions = [(bank['address'],len(bytes.fromhex(bank['hex']))) for bank in cases[0]['initial_banks']]
    rows = []
    for row in cases:
        initial = row['entry_abi']
        physical = dict(id=row['id'],name=f'vehicle DEC16 mode {row["mode"]}',entry=ENTRY,gp=initial['gp'],
            eflags=0x202|initial['eflags'],xmm=initial['xmm'],before_fp=initial['fp'],live_x87=initial['live_x87'],
            matrix=0,source=0,stop_before_entries=[RETRY,ADVANCE],strict_writes=True,max_steps=12,
            banks=[dict(address=bank['address'],before=bank['hex']) for bank in row['initial_banks']])
        phase = PHASES[row['mode']]
        if phase:
            physical['fault'] = dict(phase=phase[0],ordinal=phase[1])
        rows.append(physical)
    actual, authority = physical_original(image,rows,scratch,entries=(0x20e350,),regions=regions,capture_boundary_x87=True)
    covered, terminal = set(), {}
    carry_at_second_read = 0
    for native, original in zip(cases,actual['cases'],strict=True):
        if native['id']!=original['id']:
            raise ValueError('Vehicle descriptor decrement original row order changed')
        mode = native['mode']
        phase = PHASES[mode]
        exit = native['exit']
        live = dict(gp=original['boundary_gp'],eflags=original['boundary_eflags']&ARITHMETIC_FLAGS,
                    fp=original['after_fp'],xmm=original['boundary_xmm'],live_x87=original['boundary_x87'])
        if exit!=live or original['writes']!=native['native_writes'] or original['banks']!=[
                dict(address=bank['address'],after=bank['hex']) for bank in native['final_banks']]:
            raise ValueError(f'Vehicle descriptor decrement i386 case {native["id"]} changed state, banks or ordered stores')
        if phase:
            boundary = original['boundary']
            if (original['completed'] or boundary['phase']!=phase[0] or boundary['instruction']!=phase[2]
                    or native['continuation'] or native['cursor']!=phase[2]):
                raise ValueError(f'Vehicle descriptor decrement i386 case {native["id"]} changed fault topology')
            if mode==4 and live['eflags']&1:
                carry_at_second_read+=1
        elif not original['completed'] or original['stopped_at']!=native['continuation'] or native['cursor']!=BRANCH:
            raise ValueError(f'Vehicle descriptor decrement i386 case {native["id"]} changed continuation')
        else:
            label = f'{native["continuation"]:x}'
            terminal[label] = terminal.get(label,0)+1
        covered.update(original['executed_sites'])
    if covered!=set(mapped) or set(terminal)!={f'{RETRY:x}',f'{ADVANCE:x}'} or not carry_at_second_read:
        raise ValueError('Vehicle descriptor decrement missed a branch, status witness or physical site')
    return dict(passed=True, cases=len(cases), hardware=authority, observed_sites=len(covered),
                ordered_stores=sum(len(case['writes']) for case in actual['cases']), continuations=terminal,
                first_read_rejections=count, write_rejections=count, observed_write_rejections=count,
                second_read_rejections=count, second_read_retained_carry=carry_at_second_read,
                original_sha256=NEW_PIN, original_code_sha256=PHYSICAL_PIN, original_instruction_patches=[])


def qualify(args,scratch,report):
    canonical = (ROOT/SOURCE).read_text()
    alias, metadata = specialize(canonical)
    staged = '20fa84' not in metadata.get('native_spatial_owners', [])
    if staged:
        alias, entries = binding.install(canonical,alias)
        if entries != ['20fa84']:
            raise ValueError('Expected staged vehicle descriptor decrement')
    if (binding.install(canonical,alias)!=(alias,['20fa84']) or
            neighbor.install(canonical,alias)!=(alias,['20f9fd'])):
        raise ValueError('Vehicle descriptor decrement or neighboring result alias changed')
    header = (ROOT/HEADER).read_text()
    canonical_sites = binding.SITE.findall(binding.prepared_reference(canonical))
    declared = header.split('sites[]{',1)[1].split('};',1)[0]
    declared_sites = re.findall(r'0x([0-9a-f]+)u',declared.replace('decrement','0x20b184u').replace('reread','0x20b188u').replace('branch','0x20b18du'))
    composition = (ROOT/COMPOSITION).read_text().split('vehicle_sites={{\n',1)[1].split('}};',1)[0]
    remap = re.findall(r'\{0x([0-9a-f]+)u,0x([0-9a-f]+)u\}',composition)
    mapped = [int(pc,16)+DELTA for pc in canonical_sites]
    expected = list(zip(canonical_sites,(f'{pc:x}' for pc in mapped),strict=True))
    index = remap.index(expected[0])
    if declared_sites!=canonical_sites or remap[index:index+len(expected)]!=expected:
        raise ValueError('Vehicle descriptor decrement production instruction map changed')
    report.update(staged=staged, canonical_sha256=binding.digest(canonical), alias_sha256=binding.digest(alias),
                  owner_sha256=binding.digest(binding.OWNER.search(alias)[0]), mapped_sites=[f'{pc:x}' for pc in mapped],
                  header_sha256=binding.digest(header), binder_sha256=binding.digest(Path(binding.__file__).read_text()),
                  fixture_sha256=binding.digest((ROOT/FIXTURE).read_text()), provider_sha256=binding.digest((ROOT/PROVIDER).read_text()),
                  profiles={})
    (scratch/'vehicle_descriptor_decrement_original.inc').write_text(exports(canonical))
    flags = ['-std=c++20','-O2','-g0','-fno-fast-math','-ffp-contract=off','-frounding-math',
             *(f'-I{path}' for path in (ROOT/'include',ROOT/'src',ROOT/'tests',scratch))]
    if args.full_syntax:
        if staged:
            with patch('specialize_native_operands.specialize',return_value=(alias,metadata)):
                accounted, manifest, _ = instrument_translation(alias,canonical,SOURCE,ROOT)
        else:
            accounted, manifest, _ = instrument_translation(alias,canonical,SOURCE,ROOT)
        owner, = (row for row in manifest['functions'] if row['symbol']=='209a50')
        if owner['literal_sites']!=1452 or owner['dynamic_instruction_forwarders']:
            raise ValueError('Vehicle descriptor decrement changed the accounting owner identity')
        for name, text in (('ordinary',alias),('accounted',accounted)):
            path = scratch/f'{name}.cpp'
            path.write_text(text)
            run([args.compiler,*flags,'-fsyntax-only',path],scratch)
        report['accounted_alias_sha256'] = binding.digest(accounted)
    for name, count in (('release',args.cases),('sanitized',args.sanitized_cases)):
        if not count and (name!='release' or not args.hardware_cases):
            continue
        extra = [] if name=='release' else ['-O1','-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-pie','-no-pie']
        binary = scratch/name
        run([args.compiler,*flags,*extra,ROOT/FIXTURE,'-o',binary],scratch)
        if count:
            report['profiles'][name] = json.loads(run([binary,str(count),'native'],scratch,dict(os.environ,**{REFERENCE:''})))
        if name=='release' and args.hardware_cases:
            report['hardware'] = hardware(binary,args.hardware_cases,mapped,scratch)
    report['passed'] = True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler',default='c++')
    parser.add_argument('--cases',type=int,default=96)
    parser.add_argument('--sanitized-cases',type=int,default=48)
    parser.add_argument('--hardware-cases',type=int,default=0)
    parser.add_argument('--full-syntax',action='store_true')
    parser.add_argument('--report',type=Path,required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    report = dict(passed=False,scratch=str(scratch),compiler=args.compiler)
    try:
        qualify(args,scratch,report)
    except BaseException as error:
        report['error'] = str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
