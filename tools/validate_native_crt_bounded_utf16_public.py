#!/usr/bin/env python3
"""Run bounded UTF-16 through public ABI slices of installed providers."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import subprocess
import sys

from generated_routine_ownership import function_bodies
from native_crt_allocation_replacements import install as bind_mappack
from native_frame_misc_replacements import install_combat_native_entries, install_file_seek, install_map_world_crt
from validate_native_crt_bounded_utf16 import HEADER, ROOT, STACK_STORE, compare, hardware_with_input_controls, original, sha
from validate_native_crt_formatter_output import DRIVER

PROVIDERS = {
    "network": ("src/network/source_network_session_startup_tu15_generated.cpp",
                "source_run_network_session_startup_tu15", "32a8ed", install_file_seek, "tu15"),
    "map_world": ("src/runtime/source_map_world_support_tu15_generated.cpp",
                  "source_run_map_world_support_tu15", "32a8ed", install_map_world_crt, "tu15"),
    "combat": ("src/gameplay/units/source_combat_action_tu15_generated.cpp",
               "source_run_combat_action_tu15", "32a8ed", install_combat_native_entries, "tu15"),
    "mappack11": ("src/gameplay/units/death_startup_runtime_generated.cpp",
                  "source_run_death_startup_bodies_1_1", "326d7d", bind_mappack, "mappack11"),
}

MAP_WRAPPER = r'''
void run_utf16_mappack_public_fixture(SourcePhysicsContactMemory& memory, std::uint32_t entry,
    SourcePhysicsWorldRuntimeAbi& abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices& services, const SourcePhysicsContactRecordObserver& observe) {
    SourceUnitAnimationRuntimeAbi converted{};
    static_cast<SourcePhysicsContactRuntimeAbi&>(converted) = abi;
    SourceDeathWorldSchedulerServices actual;
    actual.runtime.instruction = services.instruction;
    try {
        source_run_death_startup_1_1(memory, entry, converted, fp, actual, observe);
    } catch (...) {
        abi = converted;
        throw;
    }
    abi = converted;
}
'''
MAP_UNREACHED = r'''
namespace halo2 {
bool source_death_object_phases_owns_entry_1_1(std::uint32_t) {
    throw std::runtime_error("UTF-16 public fixture reached another provider");
}
void source_run_death_object_phases_1_1(SourcePhysicsContactMemory&, std::uint32_t,
    SourceUnitAnimationRuntimeAbi&, SourcePhysicsFactoryFloatingPoint,
    const SourceDeathWorldSchedulerServices&, const SourcePhysicsContactRecordObserver&) {
    throw std::runtime_error("UTF-16 public fixture reached another provider");
}
}
'''


def slice_public(alias, public, name):
    head = re.search(r"^(?:\[\[gnu::noinline\]\] )?static void run_[0-9a-f]+\(\w+ &\);",
                     alias,re.M)
    if head is None:
        raise ValueError("Missing generated provider state boundary")
    matches = {fn.symbol:body for fn,body in function_bodies(alias) if fn.symbol==name}
    public_entry = re.search(rf"^void {public}\([^\n]*.*?^\}}",alias,re.M|re.S)
    assert public_entry is not None
    owner, entry = matches[name],public_entry[0]
    route = f"case 0x{name}u:run_{name}(s);break;"
    assert entry.count(route)==1 and "copy_bounded_utf16" in owner
    retained_cases = re.sub(r"^case 0x([0-9a-f]+)u:.*\n",lambda m:m[0] if m[1]==name else "",entry,flags=re.M)
    state_alias = re.search(r"^using AnimationSelectionState=State;$",alias,re.M)
    state_alias = "" if state_alias is None else state_alias[0]+"\n"
    return alias[:head.start()]+owner+"\n"+state_alias+"} // namespace\n"+retained_cases+"\n"


def run_provider(label, values, original_inputs, scratch, compiler):
    source, public, name, binder, profile = values
    canonical=(ROOT/source).read_text()
    if profile=="mappack11":
        alias,entries=binder(canonical,canonical,specialized=False)
    else:
        alias,entries=binder(canonical,canonical,literal=False)
    assert entries[name]["observation_sites"]==31
    sliced=slice_public(alias,public,name)
    if profile=="mappack11":
        sliced+=MAP_WRAPPER
        public="run_utf16_mappack_public_fixture"
    sliced+="\n} // namespace halo2\n"
    if profile=="mappack11":
        sliced+=MAP_UNREACHED
    unit=scratch/(label+".cpp")
    unit.write_text(sliced)
    binary=scratch/("public-"+label)
    command=[compiler,"-std=c++20","-O2","-fno-fast-math","-ffp-contract=off","-frounding-math",
             "-ffunction-sections","-fdata-sections",f"-DHALO2_TEST_BOUNDED_UTF16_PUBLIC_PROVIDER={public}",
             "-DHALO2_TEST_NATIVE_FORMATTER_FLUSH",*[f"-I{ROOT/n}" for n in ("src","include","tests")],
             str(DRIVER),str(unit)]
    if profile=="mappack11":
        command+=[str(ROOT/"src/gameplay/units/death_startup_runtime.cpp")]
    command+=["-Wl,--gc-sections","-o",str(binary)]
    process=subprocess.run(command,capture_output=True,text=True,timeout=180)
    if process.returncode:
        raise ValueError(f"{label}: {process.stderr[-7000:]}")
    rows_path, observed, _=original_inputs[profile]
    # The public ABI gives callers a saved frame at instructions, not a
    # pointer into the provider's private registers. Live mutation cases
    # stay in the independent direct-kernel hardware check.
    accepted=[case for case in observed if "mutation" not in case]
    requests=json.loads(rows_path.read_text())
    filtered=scratch/(label+"-requests.json")
    filtered.write_text(json.dumps([row for row in requests if "mutation" not in row],separators=(",",":")))
    result=compare(binary,profile,filtered,accepted)
    return dict(provider=source,production_entry=public,binding=entries[name],build=command,
                sliced_source_sha256=sha(unit),scoped_comparisons=result,original_cases=len(accepted))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report",type=Path,required=True)
    parser.add_argument("--compiler",default="g++")
    parser.add_argument("--provider",action="append",choices=PROVIDERS)
    args=parser.parse_args()
    scratch=Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    execute,tracer=hardware_with_input_controls(scratch)
    sources=[Path(__file__),HEADER,STACK_STORE,DRIVER,*(ROOT/v[0] for v in PROVIDERS.values())]
    inputs={str(p.relative_to(ROOT)):sha(p) for p in sources}
    report=dict(passed=False,inputs=inputs,results={},owned_scratch=str(scratch),retained_large_artifacts=[],
        scope="Existing public ABI and native bound body extracted from each installed raw provider. "
              "Only unrelated public switch cases were omitted. First-level parent call addresses "
              "are checked separately; unrelated routines and the whole game are outside this test.")
    try:
        with ThreadPoolExecutor(max_workers=2) as pool:
            tasks={label:pool.submit(original,label,scratch/label,execute,tracer) for label in ("tu15","mappack11")}
            corpus={label:task.result() for label,task in tasks.items()}
            tasks={label:pool.submit(run_provider,label,PROVIDERS[label],corpus,scratch,args.compiler)
                   for label in args.provider or PROVIDERS}
            for label,task in tasks.items():
                report["results"][label]=task.result()
        assert all(sha(ROOT/p)==value for p,value in inputs.items())
        report["passed"]=True
    except Exception as error:
        report["error"]=str(error)
        raise
    finally:
        args.report.write_text(json.dumps(report,indent=2,sort_keys=True)+"\n")
    return 0


if __name__=="__main__":
    raise SystemExit(main())
