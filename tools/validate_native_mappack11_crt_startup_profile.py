#!/usr/bin/env python3
"""Compile opt-in legacy CRT adapters through the actual startup ABI in scratch."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parents[1]
STARTUP = ROOT / "src/gameplay/units/death_startup_runtime_generated.cpp"
NARROW = ROOT / "src/platform/native_mappack11_crt_narrow.hpp"
PUBLIC = ROOT / "include/halo2/death_startup_runtime.hpp"
WORLD_STATE = ROOT / "src/physics/runtime/physics_world_runtime_internal.hpp"

BRIDGE = r'''
#include "halo2/death_startup_runtime.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "platform/native_mappack11_crt_narrow.hpp"

namespace halo2 {
using namespace physics_world_runtime_detail;

SourcePhysicsContactRuntimeServices narrow_contact_services(const SourceDeathWorldSchedulerServices& startup) {
    SourcePhysicsContactRuntimeServices contact;
    contact.instruction = startup.runtime.instruction;
    contact.required_owner = [&](auto& memory, const auto& call, auto& abi, const auto& observe) {
        if (!startup.runtime.required_owner) throw std::runtime_error("Legacy CRT has no required owner");
        SourceUnitAnimationRuntimeAbi child{};
        static_cast<SourcePhysicsContactRuntimeAbi&>(child) = abi;
        startup.runtime.required_owner(memory,call,child,observe);
        abi = static_cast<const SourcePhysicsContactRuntimeAbi&>(child);
    };
    return contact;
}

void verify_map_pack11_startup_formatter(SourcePhysicsContactMemory& bank,
        const SourceUnitAnimationRuntimeCall& call, SourceUnitAnimationRuntimeAbi& abi,
        SourcePhysicsFactoryFloatingPoint fp, const SourceDeathWorldSchedulerServices& startup,
        const SourcePhysicsContactRecordObserver& observe) {
    const auto runtime = narrow_contact_services(startup);
    constexpr auto image = SourcePhysicsContactImage::MapPack11;
    if (call.tail || call.target != 0x327f10u ||
        (call.instruction != 0x11e0ffu && call.instruction != 0x1c7eadu) ||
        physics_step_detail::r(bank,abi.gp[4]) != call.instruction+5u)
        throw std::runtime_error("Unverified legacy formatter startup caller");
    if (!abi.floating_point) abi.floating_point = fp;
    const physics_step_detail::FpScope environment{*abi.floating_point};
    WorldState state{bank,observe,runtime,image};
    state.load(abi);
    native_mappack11_crt_float::format_narrow_buffer<false>(state,[](auto& child, auto target, auto site) {
        child.required(site,target,false);
    });
    static_cast<SourcePhysicsContactRuntimeAbi&>(abi) = state.save();
}

void verify_map_pack11_startup_constructor(SourcePhysicsContactMemory& bank,
        SourceUnitAnimationRuntimeAbi& abi, SourcePhysicsFactoryFloatingPoint fp,
        const SourceDeathWorldSchedulerServices& startup, const SourcePhysicsContactRecordObserver& observe) {
    if (!abi.floating_point) abi.floating_point = fp;
    const physics_step_detail::FpScope environment{*abi.floating_point};
    const auto runtime = narrow_contact_services(startup);
    WorldState state{bank,observe,runtime,SourcePhysicsContactImage::MapPack11};
    state.load(abi);
    native_mappack11_crt_float::construct_cold_narrow_formatters(state);
    static_cast<SourcePhysicsContactRuntimeAbi&>(abi) = state.save();
}
} // namespace halo2
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler",default="g++")
    parser.add_argument("--report",type=Path,required=True)
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    paths = (STARTUP,NARROW,PUBLIC,WORLD_STATE,Path(__file__).resolve())
    source_pins = lambda: {str(path.relative_to(ROOT)):hashlib.sha256(path.read_bytes()).hexdigest() for path in paths}
    report = dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[],sources=source_pins(),
                  compile_only=True,production_dispatch_changed=False,
                  configured_startup_executed=False)
    try:
        bridge = scratch/"startup-profile.cpp"
        bridge.write_text(BRIDGE)
        argv = [args.compiler,"-std=c++20","-fno-fast-math","-Iinclude","-Isrc","-fsyntax-only",str(bridge)]
        report["compile_command"] = argv
        report["bridge_sha256"] = hashlib.sha256(bridge.read_bytes()).hexdigest()
        subprocess.run(argv,check=True,text=True,capture_output=True,timeout=60,cwd=ROOT)
        assert source_pins()==report["sources"]
        report["passed"] = True
    except Exception as failure:
        report["error"] = str(failure)
        if getattr(failure,"stderr",None):
            report["stderr"] = failure.stderr[-12000:]
        raise
    finally:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(report,indent=2)+"\n")


if __name__ == "__main__":
    main()
