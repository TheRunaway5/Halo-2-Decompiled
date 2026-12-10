#!/usr/bin/env python3
"""Qualify the native vehicle query gate against its pinned source and TU1.5 i386."""

import argparse
from collections import Counter
from hashlib import sha256
import json
import os
from pathlib import Path
import re
from unittest.mock import patch

from instrument_native_execution import instrument_translation
import native_vehicle_contact_filter_20f9a0_replacements as filter_binding
import native_vehicle_descriptor_query_20f9b5_replacements as binding
from specialize_native_operands import specialize
from validate_native_vehicle_wheel_offset_20e414 import COMPOSITION, PROVIDER, ROOT, SOURCE, run


HEADER = 'src/physics/vehicles/native_tu15_vehicle_descriptor_query_20f9b5.hpp'
FIXTURE = 'tests/native_tu15_vehicle_descriptor_query_20f9b5_tests.cpp'
DELTA = 0x4900
ENTRY, RECHECK, CHILD, CHILD_RETURN, TARGET = 0x20f9b5, 0x20f9c0, 0x20f9f8, 0x20f9fd, 0x22e390
PUSH_SITES = (0x20f9f0, 0x20f9f5, 0x20f9f6, 0x20f9f7)
AFTER_PUSH = (0x20f9f1, 0x20f9f6, 0x20f9f7, CHILD)
PHYSICAL_PIN = '1cb5c7945f89e20ffd41235562ca83c62c59c41897bdf6df5b6fd349bab166b1'


def exports(canonical):
    def wrapper(name, stage):
        exits = ''.join(f'{binding.exit_label(pc)}: return 0x{pc}u;\n' for pc in (binding.CALL,*binding.EXITS[:2]))
        return (f'static std::uint32_t {name}(MotionState &s,std::uint32_t entry) {{\n'
                f'    if (entry==0x{binding.RECHECK}u) goto L{binding.RECHECK};\n'
                f'{stage}{exits}}}\n')

    return (wrapper('retained',binding.atomic_fallback(binding.prepared_reference(canonical)))
            + wrapper('selected',binding.bound_stage(canonical)))


def hardware(binary, count, mapped, scratch):
    from capstone.x86_const import X86_OP_IMM
    from validate_native_vehicle_motion_prologue_tu15 import NEW_DEFAULT, NEW_PIN, Xbe, _Code, compare, complete_body, original_execution

    image = Xbe(NEW_DEFAULT)
    if sha256(image.data).hexdigest() != NEW_PIN or sha256(image.read(ENTRY,CHILD-ENTRY)).hexdigest() != PHYSICAL_PIN:
        raise ValueError('Vehicle query original input or code changed')
    code = _Code(image,'.text')
    for pc, following in zip(mapped, [*mapped[1:],CHILD], strict=True):
        statement = code.at(pc)
        if statement.address != pc or pc+statement.size != following:
            raise ValueError(f'Vehicle query original instruction changed at {pc:x}')
    call = code.at(CHILD)
    if call.mnemonic != 'call' or call.operands[0].imm != TARGET or call.address+call.size != CHILD_RETURN:
        raise ValueError('Vehicle query genuine child or return changed')
    scanned = [code.at(pc) for pc in complete_body(code,0x20e350).code if pc not in mapped]
    incoming = {(insn.address,insn.operands[0].imm) for insn in scanned if insn.mnemonic.startswith('j')
                and insn.operands[0].type==X86_OP_IMM and insn.operands[0].imm in mapped}
    if incoming != {(0x20fa8d,RECHECK),(0x20fb46,ENTRY)}:
        raise ValueError('Vehicle query original incoming branches changed')

    cases = json.loads(run([binary,str(count),'hardware'],scratch))
    for row in cases:
        mode = row['id'] % 12
        if row['fault_prefix']:
            mode = row['mode']
            phase = AFTER_PUSH if mode&1 else PUSH_SITES
            exit_pc = phase[(mode//2)%4]
        elif row['entry']==ENTRY and mode<3:
            exit_pc = 0x20fa93
        elif mode<10:
            exit_pc = 0x20fa84
        else:
            exit_pc = CHILD
        if row['exit_entry']!=exit_pc:
            raise ValueError(f'Vehicle query native case {row["id"]} has an unexpected continuation')
    original = original_execution(cases,(ENTRY,RECHECK),set(mapped),scratch,NEW_DEFAULT)
    result = compare(cases,original,set(mapped),set())
    pairs = Counter(f'{row["entry"]:x}->{row["exit_entry"]:x}' for row in original['cases'])
    result.update(executed_sites=len(mapped), successful_cases=count, pre_commit_prefixes=8, post_commit_prefixes=8,
                  entry_to_exit=dict(pairs), original_instruction_steps=original['single_stepped_original_instructions'],
                  child=f'{TARGET:x}', child_return=f'{CHILD_RETURN:x}', original_code_sha256=PHYSICAL_PIN)
    return result


def qualify(args,scratch,report):
    canonical = (ROOT/SOURCE).read_text()
    alias, metadata = specialize(canonical)
    staged = '20f9b5' not in metadata.get('native_spatial_owners', [])
    if staged:
        alias, entries = binding.install(canonical,alias)
        if entries != ['20f9b5']:
            raise ValueError('Expected staged vehicle descriptor query')
    if (binding.install(canonical,alias)!=(alias,['20f9b5']) or
            filter_binding.install(canonical,alias)!=(alias,['20f9a0'])):
        raise ValueError('Vehicle descriptor query or neighboring filter alias changed')
    header = (ROOT/HEADER).read_text()
    canonical_sites = binding.SITE.findall(binding.prepared_reference(canonical))
    declarations = {binding.ENTRY: 'count_gate', binding.RECHECK: 'recheck'}
    declared = header.split('sites[]{',1)[1].split('};',1)[0]
    declared_sites = re.findall(r'0x([0-9a-f]+)u', declared.replace('count_gate','0x20b0b5u').replace('recheck','0x20b0c0u'))
    composition = (ROOT/COMPOSITION).read_text().split('vehicle_sites={{\n',1)[1].split('}};',1)[0]
    remap = re.findall(r'\{0x([0-9a-f]+)u,0x([0-9a-f]+)u\}',composition)
    mapped = [int(pc,16)+DELTA for pc in canonical_sites]
    expected = list(zip(canonical_sites,(f'{pc:x}' for pc in mapped),strict=True))
    index = remap.index(expected[0])
    if (declared_sites!=canonical_sites or remap[index:index+len(expected)]!=expected or
            any(re.search(rf'\b{name} = 0x{pc}u',header) is None for pc,name in declarations.items())):
        raise ValueError('Vehicle descriptor query production instruction map changed')
    report.update(staged=staged, canonical_sha256=binding.digest(canonical), alias_sha256=binding.digest(alias),
                  owner_sha256=binding.digest(binding.OWNER.search(alias)[0]), mapped_sites=[f'{pc:x}' for pc in mapped],
                  header_sha256=binding.digest(header), binder_sha256=binding.digest(Path(binding.__file__).read_text()),
                  fixture_sha256=binding.digest((ROOT/FIXTURE).read_text()), provider_sha256=binding.digest((ROOT/PROVIDER).read_text()),
                  profiles={})
    (scratch/'vehicle_descriptor_query_original.inc').write_text(exports(canonical))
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
            raise ValueError('Vehicle descriptor query changed the accounting owner identity')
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
            report['profiles'][name] = json.loads(run([binary,str(count),'native'],scratch))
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
