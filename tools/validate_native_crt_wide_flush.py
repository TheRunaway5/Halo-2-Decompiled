#!/usr/bin/env python3
"""Compare the wide CRT stream flush with both unchanged original i386 bodies."""

import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess

from generate_physics_live_support_tu15 import complete_body
from native_frame_misc_replacements import body, digest
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code
from specialize_native_operands import specialize
from validate_native_crt_bounded_string import DRIVER
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once, word
from validate_native_crt_wide_output import rmw_oracle
from validate_native_tu15_crt_formatter_flush import BUFFER, PROFILES, RETURN, STREAM, fixture


HEADER = ROOT / "src/physics/runtime/native_tu15_crt_wide_flush.hpp"
PROVIDER = ROOT / "src/gameplay/units/source_combat_action_tu15_generated.cpp"
ENTRY, DEVICE, ALLOCATE, HEAP, WRITE, SEEK = 0x330491, 0x332274, 0x3305E4, 0x32CF16, 0x330AC1, 0x331900
GUARD = 0x62201000
BODY_PINS = ("728eff98347f6fba3c86ecd39bbe43b178aeee1028d2be526837ee46fb935962",
             "ed93a5bfe2b941d94c63b3c5fed65cb68fb00c97f523ea2364262f25f4e6a297")
LISTING_PINS = ("ecbee5bc3b4c4624582bb65cb020af3a92466433d71fe676ccfee955a0174a22",
                "375edd164a6434da0d2569802dd4f2d34d0b5948c08722673bb9ee4188986699")
DIRECT_CALLS = {0x3304F8: DEVICE, 0x330503: ALLOCATE, 0x330530: WRITE,
                0x330567: SEEK, 0x33058A: WRITE}


def sha(path):
    return sha256(path.read_bytes()).hexdigest()


def source_pins():
    source = PROVIDER.read_text()
    prepared, _ = specialize(source)
    pins = tuple(digest(body(text, "330491", complete_cfg=True)) for text in (source, prepared))
    assert pins == BODY_PINS
    return dict(provider_sha256=sha(PROVIDER), prepared_sha256=sha256(prepared.encode()).hexdigest(),
                raw_body_sha256=pins[0], prepared_body_sha256=pins[1])


def fixtures(profile):
    delta, stdout, stderr = profile[2:5]
    rows = []

    def add(flags, *, descriptor=3, device_flags=0, stream=STREAM, pending=0, allocation=None,
            write_result=None, seek_result=None, character=0x9DB58012, result=None):
        row = fixture(profile, len(rows), entry=ENTRY, stream=stream, flags=flags, pending=pending,
                      descriptor=descriptor, device_flags=device_flags)
        stack = row["entry_abi"]["gp"][4]
        row["initial_banks"][1]["hex"] = b"".join(map(word, (RETURN, character, stream))).hex()
        row["initial_banks"].append(dict(address=GUARD-32, hex=(b"\x97" * 32).hex()))
        row["service_returns"] = []

        def service(target, continuation, arguments, output, payload=None):
            request = dict(target=target-delta, continuation=continuation-delta,
                           arguments=[value & 0xffffffff for value in arguments], eax=output & 0xffffffff)
            if payload is not None:
                request["payload_low_word"] = payload
            row["service_returns"].append(request)

        if allocation is not None:
            service(HEAP, 0x3305F4, (4096,), allocation)
        if write_result is not None:
            buffered = pending > 0
            arguments = (descriptor, BUFFER, pending) if buffered else (descriptor, stack+8, 2)
            service(WRITE, 0x330535 if buffered else 0x33058F, arguments, write_result,
                    None if buffered else character & 0xffff)
        if seek_result is not None:
            service(SEEK, 0x33056C, (descriptor, 0, 2), seek_result)
        row["expect_eax"] = character & 0xffff if result is None else result
        rows.append(row)
        return row

    for flags in (0, 0x42, 0x83, 0x80010003):
        add(flags, result=0xffff)
    add(0x99, pending=3)
    add(2, allocation=BUFFER)
    for result in (2, 1, 0, -1, 0x7fffffff):
        expected = 0x8012 if result == 2 else 0xffff
        add(2, allocation=0, write_result=result, result=expected)
        add(4 | 2, write_result=result, result=expected)
    for pending in (1, 2, 3, 6, 13):
        add(0x10a, pending=pending, write_result=pending)
        add(0xa, pending=pending, write_result=pending-1, result=0xffff)
        add(0xa, pending=pending, write_result=-1, result=0xffff)
    add(0xa, pending=-3, result=0xffff)
    for descriptor in (0, 3, 32, 63, -1, 0x80000020, 0xfffffffd):
        add(0xa, descriptor=descriptor)
        for result in (-1, 0x76543210):
            add(0xa, descriptor=descriptor, device_flags=0x20, seek_result=result)
    for stream, descriptor in ((stdout, 1), (stderr, 2)):
        add(2, stream=stream, descriptor=descriptor, device_flags=0x40, write_result=2)
        add(2, stream=stream, descriptor=descriptor, device_flags=0xc0, write_result=-1, result=0xffff)
        add(2, stream=stream, descriptor=descriptor, allocation=BUFFER)
        add(2, stream=stream, descriptor=descriptor, allocation=0, write_result=2)
    add(2, stream=stdout, descriptor=-1, allocation=BUFFER)
    for character in (0, 0x1234abcd, 0x9988ffff):
        add(6, write_result=2, character=character)
        add(0xa, character=character)
    returns = len(rows)

    row = add(0xa, result=0xef01)
    row["mutation"] = dict(site=0x330575-delta, gp=[[0, BUFFER+6], [3, 0xabcdef01]])
    row = add(6, write_result=2, result=0x9ba0)
    row["mutation"] = dict(site=0x330586-delta, gp=[[3, 0x01979ba0]])
    row["service_returns"][0]["payload_low_word"] = 0x9ba0
    row = add(0xa, result=0x4201)
    row["mutation"] = dict(site=0x330572-delta, gp=[], words=[[row["entry_abi"]["gp"][4]+4, 0x11224201]])
    row = add(2, stream=stdout, descriptor=1, device_flags=0x40, write_result=2)
    row["mutation"] = dict(site=0x330509-delta, gp=[], words=[[row["entry_abi"]["gp"][4]-8, 47]])
    row["service_returns"][0]["arguments"][0] = 47
    row = add(0xa, pending=1, result=0xffff)
    row["mutation"] = dict(site=0x330526-delta, gp=[[3, 1]])
    mutations = len(rows)-returns

    for scenario, site, address, width, is_write, registers in (
        (dict(flags=0xa), 0x330491, GUARD, 4, True, [[4, GUARD+4]]),
        (dict(flags=0xa), 0x330497, GUARD, 4, False, [[5, GUARD-12]]),
        (dict(flags=0xa), 0x330544, GUARD, 4, False, [[2, ((GUARD-profile[6]) & 0xffffffff)//4]]),
        (dict(flags=0xa), 0x330575, GUARD, 2, True, [[0, GUARD-1]]),
        (dict(flags=0xa, pending=3, write_result=3), 0x330530, GUARD, 4, True, [[4, GUARD+4]]),
        (dict(flags=6, write_result=2), 0x330586, GUARD, 2, True, [[5, GUARD-13]]),
        (dict(flags=6, write_result=-1), 0x33059b, GUARD, 4, False, [[6, GUARD-12]]),
        (dict(flags=0xa), 0x3305b7, GUARD, 4, False, [[5, GUARD]]),
    ):
        row = add(**scenario)
        row.update(exit_entry=site-delta,
                   fault=dict(instruction=site-delta, address=address, width=width, write=is_write),
                   mutation=dict(site=site-delta, gp=registers))
    return rows, returns, mutations


def with_external_returns(tracer, script):
    tracer, script = rmw_oracle(tracer, script)
    # Validate the original CALL frame after taking the hardware edge. Only
    # the child return is controlled. Firmware I/O and heap work remain with
    # the real runtime owners and are outside this caller comparison.
    tracer = replace_once(tracer, '  unsigned hits=0, mutations=0;', '''
  unsigned hits=0, mutations=0;
  const auto service_returns=limits.value("service_returns",J::array());
  unsigned service_index=0;''')
    tracer = replace_once(tracer, '   if(fault.is_null()&&current==boundary&&hits++==before_repeat)break;', '''
   if(fault.is_null()&&current==boundary&&hits++==before_repeat)break;
   if(service_index<service_returns.size()&&current==service_returns[service_index].at("target")){
    const auto& service=service_returns[service_index++];
    const auto sp=std::uint32_t(r.rsp);
    check(word(child,sp)==service.at("continuation"),"Wrong original external return address");
    unsigned offset=4;
    for(const auto& argument:service.at("arguments")){
     check(word(child,sp+offset)==argument,"Wrong original external argument");
     offset+=4;
    }
    if(service.contains("payload_low_word")){
     const auto bytes=read_hex(child,word(child,sp+8),2);
     const auto value=std::stoul(bytes.substr(0,2),nullptr,16)+256*std::stoul(bytes.substr(2,2),nullptr,16);
     check(value==service.at("payload_low_word"),"Wrong original two-byte external write payload");
    }
    row["packets"].push_back(service);
    r.rax=service.at("eax").get<std::uint32_t>();
    r.rip=service.at("continuation").get<std::uint32_t>();
    r.rsp=sp+4u;
    request(PTRACE_SETREGS,child,nullptr,&r);
    continue;
   }''')
    script = replace_once(script, "('fault','mutation','before_repeat')",
                          "('fault','mutation','before_repeat','service_returns')")
    return tracer, script


def physical(label, folder, execute):
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha(path) == pin
    code = _Code(Xbe(path), ".text")
    sites = set()
    listings = {}
    for entry, count, expected in ((ENTRY, 112, LISTING_PINS[bool(delta)]),
                                   (DEVICE, 13, profile[-1][1]), (ALLOCATE, 19, profile[-1][2])):
        current = sorted(complete_body(code, entry-delta).code)
        listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                          for pc in current)
        assert len(current) == count and sha256(listing.encode()).hexdigest() == expected
        listings[hex(entry-delta)] = dict(sites=count, listing_sha256=expected)
        sites.update(current)
    for site, target in (DIRECT_CALLS | {0x3305EF: HEAP}).items():
        assert code.at(site-delta).op_str == hex(target-delta)
    selected = dict(address_map={}, entries={f"{ENTRY-delta:x}": ENTRY-delta},
                    instruction_map={f"{pc:x}": pc for pc in sorted(sites)})
    rows, returns, mutations = fixtures(profile)
    image = "1.5" if label == "tu15" else "1.1"
    original = execute(dict(image=image, cases=rows), selected, folder / "returns")
    prefixes = {}
    boundaries = []
    external = Counter()
    for request, observed in zip(rows, original["cases"], strict=True):
        identity = request["id"]
        if identity < returns+mutations:
            assert request["service_returns"] == observed["packets"], (label, identity)
            assert observed["exit"]["gp"][0] == request["expect_eax"], (label, identity, observed["exit"]["gp"][0])
        if returns <= identity < returns+mutations:
            assert request["mutation"]["site"] in observed["instructions"]
        if identity >= returns:
            continue
        for pc in observed["instructions"]:
            if pc not in prefixes:
                prefixes[pc] = dict(request, exit_entry=pc, id=len(rows)+len(prefixes))
        for service in observed["packets"]:
            external[hex(service["target"])] += 1
            boundaries.append(dict(request, exit_entry=service["target"]))
    assert prefixes.keys() == sites, sorted(sites-prefixes.keys())
    for index, request in enumerate(boundaries, len(rows)+len(prefixes)):
        request["id"] = index
    stopped = list(prefixes.values()) + boundaries
    interrupted = execute(dict(image=image, cases=stopped), selected, folder / "prefixes")
    request = folder / "requests.json"
    request.write_text(json.dumps(rows+stopped, separators=(",", ":")))
    return request, original["cases"]+interrupted["cases"], dict(image_sha256=pin, roots=listings,
        returns=returns, observer_mutations=mutations, hardware_faults=len(rows)-returns-mutations,
        interrupted_prefixes=len(prefixes), external_entry_prefixes=len(boundaries), external_entries=external,
        hardware_steps=sum(run["single_stepped_original_instructions"] for run in (original, interrupted)),
        original_instruction_patches=original["original_instruction_patches"], backend=original["oracle_backend"])


def driver(scratch):
    harness = replace_once(DRIVER.read_text(), '#include "native_tu15_frame_misc_harness.hpp"', '''
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_crt_wide_flush.hpp"
#include "physics/runtime/native_tu15_crt_formatter_flush.hpp"
#include "physics/runtime/native_tu15_crt_stream_buffer.hpp"''')
    harness = replace_once(harness, 'native_tu15_crt_string::copy_bounded_bytes<Literal, Image, Stores>(state);', '''
        using namespace halo2::native_tu15_crt_stdio;
        constexpr auto pc = native_crt_image::Addresses<Image>::crt;
        unsigned service_index = 0;
        const auto service = [&](WorldState& current, std::uint32_t target, std::uint32_t) {
            if (stop == target) throw Interrupted{};
            const auto& response = row.at("service_returns").at(service_index++);
            const auto pointer = current.gp[4];
            const auto read = [&](std::uint32_t address, unsigned width = 4) {
                return physics_step_detail::r(current.memory, address, width);
            };
            if (target != response.at("target") || read(pointer) != response.at("continuation"))
                throw std::runtime_error("Wrong native external service or continuation");
            unsigned offset = 4;
            for (const auto& argument : response.at("arguments")) {
                if (read(pointer + offset) != argument) throw std::runtime_error("Wrong native external argument");
                offset += 4;
            }
            if (response.contains("payload_low_word") &&
                read(read(pointer + 8u), 2) != response.at("payload_low_word"))
                throw std::runtime_error("Wrong native two-byte external write payload");
            current.gp[0] = response.at("eax");
            current.pop();
        };
        flush_wide_character<Literal, Image>(state, [&](WorldState& current, std::uint32_t target, std::uint32_t site) {
            if (target == pc(0x332274u)) descriptor_device_flag<Literal, Image>(current);
            else if (target == pc(0x3305e4u)) allocate_stream_buffer<Literal, Image>(current, service);
            else service(current, target, site);
        });
        if (service_index != row.at("service_returns").size() || state.gp[0] != row.at("expect_eax"))
            throw std::runtime_error("Wrong wide stream flush result: " + std::to_string(row.at("id").get<unsigned>()));''')
    path = scratch / "wide_flush_driver.cpp"
    path.write_text(harness)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", action="append")
    parser.add_argument("--sanitizers", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    paths = (HEADER, Path(__file__), DRIVER, PROVIDER, *(ROOT / path for path in (
        "src/physics/runtime/native_crt_stack_store.hpp", "src/physics/runtime/native_tu15_crt_formatter_flush.hpp",
        "src/physics/runtime/native_tu15_crt_stream_buffer.hpp", "src/physics/runtime/native_tu15_crt_descriptor_mode.hpp",
        "src/physics/runtime/native_tu15_object_tick.hpp", "tools/validate_native_crt_bounded_utf16.py",
        "tools/validate_native_crt_wide_output.py", "tools/validate_native_tu15_crt_formatter_flush.py",
        "tools/sandbox_first_person_hardware_trace_tu15.cpp", "tools/oracle_sandbox_first_person_hardware_tu15.py")))
    inputs = {str(path.relative_to(ROOT)): sha(path) for path in paths}
    report = dict(passed=False, inputs=inputs, results=[], owned_scratch=str(scratch), retained_large_artifacts=[])
    try:
        report["combat_action_pins"] = source_pins()
        execute, tracer_sha = hardware_with_input_controls(scratch, customize=with_external_returns)
        report["generated_tracer_sha256"] = tracer_sha
        native = driver(scratch)
        report["generated_driver_sha256"] = sha(native)
        with ThreadPoolExecutor(max_workers=2) as pool:
            tasks = {label: pool.submit(physical, label, scratch / label, execute) for label in PROFILES}
            corpus = {label: task.result() for label, task in tasks.items()}
        report["original"] = {label: data[2] for label, data in corpus.items()}
        for compiler in args.compiler or ["g++", "clang++"]:
            binary = scratch / ("wide-flush-" + Path(compiler).name)
            command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                       *[f"-I{ROOT/path}" for path in ("src", "include", "tests")], str(native), "-o", str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
            build = subprocess.run(command, capture_output=True, text=True, timeout=220)
            if build.returncode:
                raise ValueError(build.stderr[-7600:])
            report["results"].append(dict(compiler=compiler, command=command, profiles={
                label: compare(binary, label, *data[:2]) for label, data in corpus.items()}))
        assert all(sha(ROOT / path) == expected for path, expected in inputs.items())
        report["passed"] = True
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
