#!/usr/bin/env python3
"""Qualify the complete native portal/sphere predicate across all three source copies."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
from specialize_native_operands import LEAVES, digest, leaf_body, specialize, CALL
import native_tu15_dominant_axis_replacements as axis
from validate_native_collision_matrix_leaves_tu15 import qualify_hardware


def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--report',type=Path)
    parser.add_argument('--native-operands',type=Path)
    parser.add_argument('--compiler',default='c++')
    parser.add_argument('--sanitize',action='store_true')
    args=parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):parser.error('Run through tools/run_test.py to own compiler outputs')
    root=Path(__file__).resolve().parents[1];scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    names=('123210','243450','14cea0');cohort=[]
    for number,path in enumerate(('src/physics/physics_live_support_tu15_generated.cpp',
        'src/rendering/shadows/source_shadow_frame_tu15_generated.cpp',
        'src/campaign/ai/source_ai_frame_tu15_generated.cpp')):
        directory=scratch/f'copy-{number}';directory.mkdir()
        source=root/path;canonical=source.read_text()
        owner=(axis.LIVE_SUPPORT,axis.SHADOW_FRAME,axis.AI_FRAME)[number]
        if args.native_operands:
            provider=args.native_operands/Path(path).relative_to('src')
            receipt=json.loads(provider.with_suffix('.operands.json').read_text())
            specialized=provider.read_text()
            assert digest(canonical)==receipt['canonical_sha256']
            assert digest(specialized)==receipt['specialized_sha256']
        else:
            specialized,receipt=specialize(canonical)
            specialized,receipt['native_dominant_axis_entries']=axis.install(
                canonical,specialized,owner,literal=True)
        # 123210 now has a complete dominant-axis replacement. Check that
        # provider's own physical fingerprint and its actual emitted body.
        pin=axis.LIVE_PIN if number==0 else axis.FRAME_PIN
        assert digest(axis.owner_body(canonical,'123210','WorldState'))==pin
        assert receipt['native_dominant_axis_entries']['123210']==dict(
            owner=owner,original_body_sha256=pin,observation_sites=31,
            literal_callbacks=True,reference_body_retained=False)
        assert leaf_body(specialized,'123210')[0]==(
            'static void run_123210(WorldState &s) {\n'
            '    halo2::native_tu15_dominant_axis::select<true, 0x123210u>(s);\n}')
        predicate=axis.owner_body(specialized,'14cea0','WorldState')
        for op,count in (('*',5),('+',2),('-',2)):
            if predicate.count(f"halo2::native_tu15_leaves::portal_binary<'{op}'>(s.fp.status,") != count:
                raise ValueError(f'{path} has an outdated checked portal predicate')
        bodies=[]
        for namespace,text in (('reference',canonical),('production',specialized)):
            selected=[]
            for name in names:
                if name!='123210':
                    original=leaf_body(canonical,name);pin=LEAVES[name][0]
                    assert digest(original[0].replace(original[1]+' &s','STATE &s')) in (pin if isinstance(pin,tuple) else (pin,))
                    assert name in receipt['native_leaves'],(path,name)
                # The prepared register-pop group has its own unindented
                # closing brace. Anchor the owner on the CFG terminator.
                body=(leaf_body(text,name)[0] if name=='123210'
                      else axis.owner_body(text,name,'WorldState'))
                if namespace=='reference':
                    body=CALL.sub(lambda match:match[1]+'u',body)
                    body=body.replace('_mm_add_ss(', 'halo2::native_tu15_leaves::ordered_add_ss(')
                    body=body.replace('_mm_mul_ss(', 'halo2::native_tu15_leaves::ordered_mul_ss(')
                    if name=='14cea0':body=body.replace('u(spill(s.fp.st(0))));s.fp.pop();',
                        'halo2::native_tu15_leaves::portal_spill_word(s.fp.st(0),s.fp.status));s.fp.pop();')
                selected.append(body)
            bodies.append('namespace '+namespace+' {\n'+'\n'.join(selected)+'\n}')
        helper=re.search(r'std::uint32_t native_single_spill\(.*?\n\}',canonical,re.S)
        (directory/'portal_predicate_leaf_bodies.inc').write_text((helper[0]+'\n' if helper else '')+'\n'.join(bodies))
        binary=directory/'portal_predicate_leaves'
        command=[args.compiler,'-std=c++20','-O2','-ffp-contract=off','-fno-fast-math','-frounding-math',
            '-I'+str(root/'include'),'-I'+str(root/'src'),'-I'+str(directory),
            str(root/'tests/native_tu15_portal_predicate_leaves_tests.cpp'),'-o',str(binary)]
        if args.sanitize:
            command[1:1]=['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer']
        subprocess.run(command,check=True)
        modes={}
        for mode in ('native','HALO2_REFERENCE_MATRIX_LEAVES','HALO2_VERIFY_MATRIX_LEAVES',
                     'HALO2_REFERENCE_PORTAL_PLANE_READS'):
            environment=dict(os.environ)
            environment.pop('HALO2_REFERENCE_PORTAL_PLANE_READS',None)
            environment.pop('HALO2_REFERENCE_MATRIX_LEAVES',None);environment.pop('HALO2_VERIFY_MATRIX_LEAVES',None)
            if mode!='native':environment[mode]='1'
            result=subprocess.run([str(binary)]+([str(directory)] if mode=='native' and number==0 else []),
                env=environment,text=True,capture_output=True)
            if result.returncode:sys.stderr.write(result.stderr);result.check_returncode()
            modes[mode]=json.loads(result.stdout)
        assert modes['native']['borrowed']==768 and modes['native']['declined']==1536
        assert modes['HALO2_REFERENCE_PORTAL_PLANE_READS']['declined']==2304
        assert all(modes['native']['faults'])
        for mode in ('HALO2_REFERENCE_MATRIX_LEAVES','HALO2_REFERENCE_PORTAL_PLANE_READS'):
            assert modes[mode]['faults']==modes['native']['faults']
        cohort.append(dict(source=path,source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
                           prepared_sha256=digest(specialized),modes=modes))
    hardware=qualify_hardware(scratch/'copy-0',(0x123210,0x243450,0x14cea0),
        ((0x4ecc0c,struct.pack('<I',0x1002300)),),initial_x87_status=0x200)
    report=dict(passed=True,cohort=cohort,hardware_reference=hardware,compiler=args.compiler,sanitized=args.sanitize,
        test_sha256=digest((root/'tests/native_tu15_portal_predicate_leaves_tests.cpp').read_text()),
        specializer_sha256=digest((root/'tools/specialize_native_operands.py').read_text()),
        axis_header_sha256=digest((root/'src/physics/runtime/native_tu15_dominant_axis.hpp').read_text()),
        native_header_sha256=hashlib.sha256((root/'src/physics/runtime/native_tu15_portal_predicate_leaves.hpp').read_bytes()).hexdigest(),
        input_coverage=['IEEE edge words','stack/vector aliases','16 stack alignments','all x87 precisions and rounding controls',
            'all SSE rounding controls and DAZ/FTZ','zero/degenerate/negative-count polygons','128-vertex portals',
            'separate distance/projection plane owners','PC53/PC64 cancellation adversary',
            'complete, short and one-sided portal plane borrows','x87 input depths 0 through 6 and all TOP values'],
        comparisons=['all memory bytes','ordered reads and stores','all GP/SSE registers','all arithmetic flags',
            'MXCSR','x87 depth/TOP','x87 exception and C1 status'],live_frame_qualification=False,
        exceptional_partial_abi_qualification='Every read and write for samples 96 to 111 with up to four vertices',
        scratch_directory=str(scratch),retained_large_artifacts=[])
    if args.report:args.report.parent.mkdir(parents=True,exist_ok=True);args.report.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
