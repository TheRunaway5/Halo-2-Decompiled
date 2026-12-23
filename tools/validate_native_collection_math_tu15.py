#!/usr/bin/env python3
"""Compare admitted live collection math with the unmodified TU1.5 i386 routines."""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
for directory in sorted(ROOT.glob(".local/*/python")):
    if (directory / "capstone").is_dir():
        sys.path.insert(0, str(directory))
        break
from validate_native_tu15_prt_helpers import physical_original, PIN

# Export the actual inputs and the production bridge outcome separately.
# New workspaces need only the managed scratch directory and original XBE.
FIXTURE = r"""
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "native_tu15_collection_mopp_tests.hpp"
namespace {
using namespace collection_segment_tests;
void emit(const void *p,size_t bytes) {
    std::cout.write(static_cast<const char *>(p),bytes);
}
void word(Word value){emit(&value,4);}
void packet(const Abi &a) {
    for(auto v:a.gp)word(v);
    word(a.eflags);word(a.floating_point->x87_control_word);word(a.x87_status);
    word(a.floating_point->mxcsr);word(a.x87_depth);
    for(unsigned i=0;i<a.x87_depth;++i)emit(&a.x87[i],10);
    for(const auto &v:a.xmm)for(auto lane:v)word(lane);
}
void emit_case(Seed &seed,Word pc,unsigned ranges) {
    seed.put(seed.abi.gp[4],0x63000000u);
    word(pc);packet(seed.abi);emit(seed.data.data(),seed.data.size());
    physics_step_detail::FpScope env(*seed.abi.floating_point);
    Fixture f(seed);
    Scope active(f.bank,f.serial,f.services,f.receipts);
    OrdinaryStores callbacks(f);
    if(pc==0x312620u) {
        check(owner::bridge(f.state),"312620 ordinary bridge refused");
        check(!callbacks.count,"312620 used ordinary stores");
    } else {
        const auto result=collection_mopp_tests::run(f,seed,false);
        check(result.entries.size()==1,"309940 failed to recurse");
        check(callbacks.count==(result.pcs[0]==0x309bf9u?6u:4u),"309940 missed a window");
    }
    check(f.receipts.checks==ranges,"missing collection admission");
    packet(f.state.save());
    emit(f.bank.view(stack,seed.data.size()).data(),seed.data.size());
    word(f.serial.load());word(f.cursor);
}
}
int main() try {
    for(unsigned i=0;i<128u;++i) {
        Seed seed(i<96u?i:i+672u);
        emit_case(seed,0x312620u,2u);
        collection_mopp_tests::Query query(i);
        emit_case(query,0x309940u,3u+query.scales);
    }
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';return 1;
}
"""

STACK = 0x600FE000
REGIONS = ((STACK, 8192), (0x46A000, 4096))
SOURCES = ["src/runtime/source_runtime_memory.cpp", "src/runtime/source_runtime_snapshot_bytes.cpp",
           "src/assets/cache_file_snapshot.cpp"]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def fingerprints(fixture=FIXTURE, script=None):
    paths = [ROOT / name for name in SOURCES] + [Path(__file__).resolve(),
             ROOT / "tools/validate_native_tu15_prt_helpers.py"]
    if script is not None:
        paths.append(Path(script).resolve())
    pending = [(None, fixture)]
    seen = set()
    while paths or pending:
        if paths:
            path = paths.pop()
            if path in seen:
                continue
            seen.add(path)
            pending.append((path, path.read_text()))
        path, text = pending.pop()
        bases = ([path.parent] if path else []) + [ROOT / "src", ROOT / "include", ROOT / "tests"]
        for name in re.findall(r'^#include "([^"\n]+)"', text, re.M):
            for parent in bases:
                if (parent / name).is_file():
                    paths.append((parent / name).resolve())
                    break
    return {str(p.relative_to(ROOT)): sha(p) for p in sorted(seen)}


def packets(data, image):
    stream = io.BytesIO(data)

    def words(n):
        return list(struct.unpack(f"<{n}I", stream.read(4*n)))

    def packet():
        gp, flags, fp = words(8), words(1)[0], words(3)
        live = [stream.read(10).hex() for _ in range(words(1)[0])]
        return dict(gp=gp, eflags=flags, before_fp=fp, live_x87=live, xmm=[words(4) for _ in range(8)])

    constants = bytearray(4096)
    for p, v in ((0x46A0D0, 0x3F800000), (0x46A0E8, 0), (0x46A25C, 0x35800000)):
        if image.read(p, 4) != struct.pack("<I", v):
            raise ValueError(f"TU1.5 constant {p:x} changed")
        struct.pack_into("<I", constants, p-0x46A000, v)
    cases, outcomes = [], []
    for i in range(256):
        pc = words(1)[0]
        row = packet()
        initial = stream.read(8192)
        first, second = struct.unpack_from("<II", initial, row["gp"][4] - STACK + 4)
        row.update(id=i, name=f"{pc:x}-{i//2}", entry=pc, matrix=first, source=second, max_steps=2000,
                   banks=[dict(address=STACK, before=initial.hex()), dict(address=0x46A000, before=constants.hex())])
        cases.append(row)
        expected = packet()
        expected["stack"] = stream.read(8192).hex()
        expected["serial"], expected["cursor"] = words(2)
        outcomes.append(expected)
    if stream.read(1):
        raise ValueError("Unexpected collection fixture trailer")
    return cases, outcomes


def validate(args, scratch, report):
    from research_mp_sandbox_update_functions import Xbe
    if sha(args.xbe) != PIN:
        raise ValueError("Original TU1.5 image identity changed")
    report["source_sha256"] = fingerprints()
    fixture = scratch / "collection_fixture.cpp"
    fixture.write_text(FIXTURE)
    binary = scratch / "collection_fixture"
    command = [args.compiler, "-std=c++20", "-O2", "-fno-fast-math", "-frounding-math", "-ffp-contract=off",
               "-ffunction-sections", "-fdata-sections", "-Wl,--gc-sections", "-pthread", "-Wno-ignored-attributes",
               "-Isrc", "-Iinclude", "-Itests", *SOURCES, str(fixture), "-o", str(binary)]
    if args.sanitizers:
        command[1:1] = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
    report["command"] = command
    compile_run = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, timeout=300)
    if compile_run.returncode:
        raise ValueError(compile_run.stderr[-5000:])
    run = subprocess.run([str(binary)], capture_output=True, timeout=90)
    if run.returncode:
        raise ValueError(run.stderr.decode()[-5000:])
    image = Xbe(args.xbe)
    cases, outcomes = packets(run.stdout, image)
    observed, proof = physical_original(image, cases, scratch, entries=(0x309940, 0x312620),
                                        regions=REGIONS, preserve_x87_prefix=True)
    report.update(original=proof, fixture_sha256=hashlib.sha256(run.stdout).hexdigest(), xbe_sha256=PIN)
    counts = {pc: dict(cases=0, stores=0) for pc in ("309940", "312620")}
    for sample, actual, original in zip(cases, outcomes, observed["cases"], strict=True):
        name = sample["name"]
        pc = sample["entry"]
        if not original["completed"] or not original["live_x87_unchanged"] or original["id"] != sample["id"]:
            raise ValueError(f"{name} missing original return")
        # Two 8-byte MOVAPS publications are separately retired by the bank.
        serial = sum(2 if len(w["written"]) == 32 else 1 for w in original["writes"])
        expected = dict(gp=original["boundary_gp"], eflags=original["boundary_eflags"], before_fp=original["after_fp"],
                        live_x87=sample["live_x87"], xmm=original["boundary_xmm"], serial=serial,
                        cursor=0x3128B1 if pc == 0x312620 else 0x309F2C,
                        stack=next(b["after"] for b in original["banks"] if b["address"] == STACK))
        for key, value in expected.items():
            if actual[key] != value:
                if key == "stack":
                    offset = next(i for i, (a, b) in enumerate(zip(value, actual[key])) if a != b) // 2
                    raise ValueError(f"{name} stack mismatch at {STACK+offset:x}")
                raise ValueError(f"{name} {key} mismatch, original {value}, direct {actual[key]}")
        count = counts[f"{pc:x}"]
        count["cases"] += 1
        count["stores"] += serial
    if any(count["cases"] != 128 for count in counts.values()) or fingerprints() != report["source_sha256"]:
        raise ValueError("Collection coverage or tested source changed")
    report.update(counts=counts, passed=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xbe", type=Path, required=True)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", default="c++")
    parser.add_argument("--sanitizers", action="store_true")
    args = parser.parse_args()
    if not os.environ.get("HALO2_TEST_SCRATCH"):
        parser.error("Run through tools/run_test.py")
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"])
    report = dict(passed=False, scratch_owner=str(scratch), retained_large_artifacts=[])
    try:
        validate(args, scratch, report)
    except Exception as error:
        report["error"] = str(error)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({key: report[key] for key in ("passed", "counts", "error") if key in report}))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
