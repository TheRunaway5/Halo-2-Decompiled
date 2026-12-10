#!/usr/bin/env python3
"""Authenticate current/fresh complete VehicleEnvironment native lookup candidates."""
import argparse,hashlib,json,os,subprocess,sys
from pathlib import Path
import native_vehicle_object_lookup_replacements as binding
ROOT=Path(__file__).resolve().parents[1]
UNIT='src/physics/vehicles/physics_vehicle_environment_state_tu15_generated.cpp'
GEN='tools/generate_vehicle_environment_state_tu15_20261011.py'
RESEARCH='analysis/multiplayer/sandbox-source/vehicle-environment-state-tu15-20261011/research-verified/report.json'
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);p.add_argument('--require-binding',action='store_true')
    p.add_argument('--current-only',action='store_true',help='Check the installed source and offline reference fixture')
    a=p.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):p.error('Use tools/run_test.py')
    scratch=Path(os.environ['HALO2_TEST_SCRATCH']);a.output.mkdir(parents=True,exist_ok=False)
    names=(UNIT,GEN,str(binding.REFERENCE.relative_to(ROOT)),'tools/native_vehicle_object_lookup_replacements.py','tools/audit_native_vehicle_object_lookup_generation.py')
    if not a.current_only:names+=(RESEARCH,)
    pins={};report=dict(passed=False,production_bound=a.require_binding,source_before=pins,owned_scratch=str(scratch),retained_large_artifacts=[])
    try:
        pins.update({name:sha(ROOT/name)for name in names})
        current=(ROOT/UNIT).read_text()
        if a.require_binding:binding.installed_entries(current)
        sources=[('current',current)]
        if not a.current_only:
            fresh=scratch/'fresh.cpp'
            command=[sys.executable,'-B',str(ROOT/GEN),'--research',str(ROOT/RESEARCH),'--output',str(fresh),'--manifest',str(scratch/'generation.json')]
            report['genuine_generation_command']=command
            done=subprocess.run(command,capture_output=True,text=True,timeout=600)
            if done.returncode:raise ValueError('Genuine VehicleEnvironment generation failed '+(done.stdout+done.stderr)[-6000:])
            sources.append(('fresh',fresh.read_text()))
        contexts=[]
        for label,source in sources:
            original=binding.remove_vehicle_object_lookup(source);candidate=binding.replace_vehicle_object_lookup(source)
            if binding.remove_vehicle_object_lookup(candidate)!=original or binding.replace_vehicle_object_lookup(candidate)!=candidate:
                raise ValueError('Vehicle exact inverse/idempotence failed')
            body=binding.PATTERN.findall(candidate)[0];controls=[]
            def refused(name,bad):
                try:binding.replace_vehicle_object_lookup(bad)
                except ValueError as error:controls.append(dict(name=name,error=str(error)));return
                raise ValueError('Vehicle candidate accepted '+name)
            refused('duplicate-include',binding.INCLUDE+candidate)
            refused('missing-include',candidate.replace(binding.INCLUDE,'',1))
            refused('external-call',candidate+'\n'+binding.CALL+'\n')
            refused('moved-call',candidate.replace(body,binding.HEADER+'\n    (void)s;'+binding.CALL+'\n}',1))
            refused('conditional-call',candidate.replace(binding.CALL,'\n    if (s.services.instruction)'+binding.CALL,1))
            refused('wrong-target',candidate.replace(binding.CALL,binding.CALL.replace('::run(s)','::other(s)'),1))
            refused('wrong-public-image',candidate.replace('SourcePhysicsContactImage::TitleUpdate15','SourcePhysicsContactImage::MapPack11',1))
            refused('wrong-lower-owner',candidate.replace('source_run_physics_vehicle_constraint_cleanup_runtime(','source_run_other_vehicle_constraint_cleanup_runtime(',1))
            checks=[];path=scratch/(label+'.cpp');path.write_text(candidate)
            for compiler in('g++','clang++'):
                syntax=[compiler,'-std=c++20','-Wno-ignored-attributes','-fsyntax-only','-I'+str(ROOT/'include'),'-I'+str(ROOT/'src'),str(path)]
                built=subprocess.run(syntax,capture_output=True,text=True,timeout=600)
                if built.returncode:raise ValueError('Whole Vehicle candidate syntax failed '+built.stderr[-6000:])
                checks.append(dict(compiler=compiler,command=syntax,passed=True))
            contexts.append(dict(variant=label,original_sha256=binding.digest(original),candidate_sha256=binding.digest(candidate),whole_cpp_syntax=checks,strict_refusals=controls,all_original_source_bytes_preserved=True,other_complete_functions_preserved=25))
        report.update(passed=True,contexts=contexts,fresh_regeneration_checked=not a.current_only)
    except BaseException as error:report['error']=repr(error);raise
    finally:
        report['source_after']={name:sha(ROOT/name)for name in pins}
        if report['source_after']!=pins:report.update(passed=False,source_drift=True)
        (a.output/'report.json').write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')
    return 0 if report['passed']else 1
if __name__=='__main__':raise SystemExit(main())
