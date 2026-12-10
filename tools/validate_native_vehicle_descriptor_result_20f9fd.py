#!/usr/bin/env python3
"""Qualify the native vehicle descriptor result against its pinned source and TU1.5 i386."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import re
from unittest.mock import patch

from instrument_native_execution import instrument_translation
import native_vehicle_descriptor_query_20f9b5_replacements as neighbor
import native_vehicle_descriptor_result_20f9fd_replacements as binding
from specialize_native_operands import specialize
from validate_native_vehicle_wheel_offset_20e414 import COMPOSITION, PROVIDER, ROOT, SOURCE, run


HEADER = 'src/physics/vehicles/native_tu15_vehicle_descriptor_result_20f9fd.hpp'
FIXTURE = 'tests/native_tu15_vehicle_descriptor_result_20f9fd_tests.cpp'
DELTA = 0x4900
ENTRY, CHILD, CHILD_RETURN, TARGET = 0x20f9fd, 0x20fa7f, 0x20fa84, 0x22fea0
FIRST_CALL, FIRST_TARGET = 0x20f9f8, 0x22e390
STORES = (0x20fa41, 0x20fa7a, 0x20fa7b, 0x20fa7c)
AFTER_STORE = (0x20fa45, 0x20fa7b, 0x20fa7c, 0x20fa7d)
PHYSICAL_PIN = 'd381da42f1e5320fa68d39c155505dae6e336480101aa5b3c3ad79787e3668ea'
REFERENCE = 'HALO2_REFERENCE_VEHICLE_DESCRIPTOR_RESULT_20F9FD'


def exports(canonical):
    def wrapper(name, stage):
        return (f'static std::uint32_t {name}(MotionState &s) {{\n{stage}'
                f'{binding.CHILD_LABEL}: return 0x{binding.CALL}u;\n}}\n')

    return (wrapper('retained',binding.retained_reference(binding.prepared_reference(canonical)))
            + wrapper('selected',binding.bound_stage(canonical)))


def hardware(binary, count, mapped, scratch):
    from capstone.x86_const import X86_OP_IMM
    from validate_native_vehicle_motion_prologue_tu15 import NEW_DEFAULT, NEW_PIN, Xbe, _Code, compare, complete_body, original_execution

    image = Xbe(NEW_DEFAULT)
    if sha256(image.data).hexdigest() != NEW_PIN or sha256(image.read(ENTRY,CHILD-ENTRY)).hexdigest() != PHYSICAL_PIN:
        raise ValueError('Vehicle descriptor result original input or code changed')
    code = _Code(image,'.text')
    for pc, following in zip(mapped,[*mapped[1:],CHILD],strict=True):
        statement = code.at(pc)
        if statement.address!=pc or pc+statement.size!=following:
            raise ValueError(f'Vehicle descriptor result original instruction changed at {pc:x}')
    for site,target,resume in ((FIRST_CALL,FIRST_TARGET,ENTRY),(CHILD,TARGET,CHILD_RETURN)):
        call = code.at(site)
        if call.mnemonic!='call' or call.operands[0].imm!=target or site+call.size!=resume:
            raise ValueError(f'Vehicle descriptor genuine child route changed at {site:x}')
    scanned = [code.at(pc) for pc in complete_body(code,0x20e350).code if pc not in mapped]
    if any(insn.mnemonic.startswith('j') and insn.operands[0].type==X86_OP_IMM and
           insn.operands[0].imm in mapped for insn in scanned):
        raise ValueError('Vehicle descriptor result gained an external branch')
    if image.read(0x46a16c,4).hex()!='cdcc4c3e' or image.read(0x46a35c,4).hex()!='6666a63f':
        raise ValueError('Vehicle descriptor result original threshold constants changed')

    cases = json.loads(run([binary,str(count),'hardware'],scratch,dict(os.environ,**{REFERENCE:''})))
    for row in cases:
        mode = row['mode']
        phase = AFTER_STORE if mode&1 else STORES
        exit_pc = phase[(mode//2)%4] if row['fault_prefix'] else CHILD
        if row['entry']!=ENTRY or row['exit_entry']!=exit_pc:
            raise ValueError(f'Vehicle descriptor result native case {row["id"]} missed its boundary')
    original = original_execution(cases,(ENTRY,),set(mapped),scratch,NEW_DEFAULT)
    result = compare(cases,original,set(mapped),set())
    fstp = [row for row in original['cases'] if 0x20fa41 in row['instructions']]
    if not any(row['exit']['x87_status'] & 0x200 for row in fstp):
        raise ValueError('Physical descriptor result cases missed x87 rounding direction C1')
    result.update(executed_sites=len(mapped), successful_cases=count, pre_commit_prefixes=16, post_commit_prefixes=16,
                  fistp_cases=len(fstp), fistp_c1_set=sum(bool(row['exit']['x87_status']&0x200) for row in fstp),
                  nonempty_x87_inputs=sum(bool(row['entry_abi']['x87_values']) for row in cases),
                  original_instruction_steps=original['single_stepped_original_instructions'],
                  child=f'{TARGET:x}', child_return=f'{CHILD_RETURN:x}', original_code_sha256=PHYSICAL_PIN)
    return result


def qualify(args,scratch,report):
    canonical = (ROOT/SOURCE).read_text()
    alias, metadata = specialize(canonical)
    staged = '20f9fd' not in metadata.get('native_spatial_owners', [])
    if staged:
        alias, entries = binding.install(canonical,alias)
        if entries != ['20f9fd']:
            raise ValueError('Expected staged vehicle descriptor result')
    if (binding.install(canonical,alias)!=(alias,['20f9fd']) or
            neighbor.install(canonical,alias)!=(alias,['20f9b5'])):
        raise ValueError('Vehicle descriptor result or neighboring query alias changed')
    header = (ROOT/HEADER).read_text()
    canonical_sites = binding.SITE.findall(binding.prepared_reference(canonical))
    declared = header.split('sites[]{',1)[1].split('};',1)[0]
    declared_sites = re.findall(r'0x([0-9a-f]+)u',declared.replace('entry','0x20b0fdu').replace('integer_result','0x20b141u'))
    composition = (ROOT/COMPOSITION).read_text().split('vehicle_sites={{\n',1)[1].split('}};',1)[0]
    remap = re.findall(r'\{0x([0-9a-f]+)u,0x([0-9a-f]+)u\}',composition)
    mapped = [int(pc,16)+DELTA for pc in canonical_sites]
    expected = list(zip(canonical_sites,(f'{pc:x}' for pc in mapped),strict=True))
    index = remap.index(expected[0])
    if declared_sites!=canonical_sites or remap[index:index+len(expected)]!=expected:
        raise ValueError('Vehicle descriptor result production instruction map changed')
    report.update(staged=staged, canonical_sha256=binding.digest(canonical), alias_sha256=binding.digest(alias),
                  owner_sha256=binding.digest(binding.OWNER.search(alias)[0]), mapped_sites=[f'{pc:x}' for pc in mapped],
                  header_sha256=binding.digest(header), binder_sha256=binding.digest(Path(binding.__file__).read_text()),
                  fixture_sha256=binding.digest((ROOT/FIXTURE).read_text()), provider_sha256=binding.digest((ROOT/PROVIDER).read_text()),
                  profiles={})
    (scratch/'vehicle_descriptor_result_original.inc').write_text(exports(canonical))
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
            raise ValueError('Vehicle descriptor result changed the accounting owner identity')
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
