#!/usr/bin/env python3
"""Compare the CRT variadic string buffer and its routed children on i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import re
import subprocess
import sys

from native_frame_misc_replacements import body, digest
from native_model_marker_lookup_replacements import function
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from specialize_native_operands import specialize
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha
from validate_native_crt_formatter_output import (
    BOUNDED_HEADER, BOUNDED_PINS, BUFFER, COUNTS, DRIVER, ENTRIES, INPUT,
    PARSER_SOURCE_PIN, PROVIDER as LIVE_SUPPORT, RETURN, extract_bounded_parser, word,
)


ENTRY, PARENT, PARSER, FLUSH = 0x32A895, 0x1562D0, 0x32D258, 0x32D0B1
FORMAT, ALTERNATE, GUARD = 0x61310000, 0x61310200, 0x61501000
PROVIDER = ROOT / "src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp"
BODY_PINS = (
    "e11f37d88b9cc9d42a75bb528ab918bafc71477825936c6e94af20efcf7d65a0",
    "806ae7f64198ba030359fb124796ecbb4908f98b80facaacc086d926cb5af4b4",
)
LISTINGS = {
    "tu15": "6fddfe67326912b94c55eeca00419d6ba7c57cf1479102478de1dcc426db4840",
    "mappack11": "54e13fb3dec0c5003a58e59411787c0a7314c8d04bff8df9fec1b32decdd5247",
}
CHILDREN = ((0x32A8BF, 0x32A8C4, PARSER), (0x32A8E0, 0x32A8E5, FLUSH))


def source_routes():
    raw = PROVIDER.read_text()
    prepared, _ = specialize(raw)
    for text, expected in zip((raw, prepared), BODY_PINS, strict=True):
        wrapper = body(text, "32a895", complete_cfg=True)
        assert digest(wrapper) == expected
        parent = body(text, f"{PARENT:x}", complete_cfg=True)[0]
        assert parent.count("s.push(0x1562feu,0x156303u);run_32a895(s);") == 1
        dispatcher = re.search(r"^static void dispatch\(WorldState &s,[^\n]+", text, re.M)[0]
        public = re.search(r"^void source_run_multiplayer_engines_tu15\(.*?^}", text, re.M | re.S)[0]
        assert "constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;" in public
        assert public.count("case 0x32a895u:run_32a895(s);break;") == 1
        assert dispatcher.count("case 0x32a895u:run_32a895(s);return;") == 1
        for call, resume, child in CHILDREN:
            assert f"case 0x{child:x}u:" not in dispatcher
            assert wrapper[0].count(
                f"target=0x{child:x}u;s.push(0x{call:x}u,0x{resume:x}u);dispatch(s,target,0x{call:x}u,false);"
            ) == 1
    world = (ROOT / "src/physics/physics_live_world_tu15.cpp").read_text()
    assert "if(source_physics_live_support_tu15_owns_entry(c.target)) {" in world
    assert re.search(r"source_run_physics_live_support_tu15\(m,c.target,a,fp,services\(\),o\);return;", world)
    live = LIVE_SUPPORT.read_text()
    public = re.search(r"^void source_run_physics_live_support_tu15\(.*?^}", live, re.M | re.S)[0]
    assert all(f"case 0x{child:x}u:run_{child:x}(s);break;" in public for _, _, child in CHILDREN)
    return dict(raw_provider_sha256=sha(PROVIDER), prepared_provider_sha256=sha256(prepared.encode()).hexdigest(),
                raw_body_sha256=BODY_PINS[0], prepared_body_sha256=BODY_PINS[1],
                direct_parent=f"{PARENT:x}", parent_call="1562fe", parent_resume="156303",
                children=[dict(call=f"{a:x}", resume=f"{b:x}", owner=f"{c:x}") for a, b, c in CHILDREN])


def fixtures(profile, image, bounded):
    delta = profile[2]
    table, locale, locale_table, methods = ((0x41bd58, 0x469820, 0x41bfd8, 0x469bc0) if delta else
                                            (0x41f7c8, 0x46e8e0, 0x41fa48, 0x46ec80))
    blocks = ((table, 89), (0x32d9bf-delta, 32), (locale, 4), (locale_table, 512))
    rows = []

    def add(fmt, expected, args=(), *, destination=BUFFER, capacity=0x7fffffff):
        index = len(rows)
        row = fixture(profile, index, 0, 0, True)
        sp = row["entry_abi"]["gp"][4]
        rng = random.Random(ENTRY + index)
        tail = (destination, capacity, FORMAT, ALTERNATE) if bounded else (destination, FORMAT, *args)
        banks = [(p, image.read(p,n)) for p,n in blocks]
        banks.extend(((sp-768, rng.randbytes(768) + b"".join(map(word, (RETURN, *tail))) + bytes(16)),
                      (FORMAT, fmt + b"\0"), (BUFFER, rng.randbytes(64)), (INPUT, b"ab\0"),
                      (ALTERNATE, b"".join(map(word, args)) + bytes(16))))
        row.update(entry=(0x32BA80 if bounded else ENTRY)-delta,
                   expected=expected, initial_banks=[dict(address=at, hex=bank.hex()) for at,bank in banks])
        rows.append(row)
        return row

    for dest in (BUFFER, 0):
        for fmt, output, args in (
            (b"", b"", ()), (b"Ab9", b"Ab9", ()), (b"!%%?", b"!%?", ()),
            (b"%5s", b"   ab", (INPUT,)), (b"%-5s", b"ab   ", (INPUT,)),
            (b"%c:%c:%s", b"A:Z:ab", (0x41, 0x5a, INPUT)), (b"%s%s", b"abab", (INPUT, INPUT)),
        ):
            add(fmt, len(output), args, destination=dest)
    normal = len(rows)

    if bounded:
        add(b"AB", 2, capacity=2)
        add(b"AB", -1, capacity=1)
    else:
        # Shorten only the live wrapping stream just before the DEC. The
        # untouched CRT then enters the real overflow flush owner.
        overflow = add(b"AB", 2)
        sp = overflow["entry_abi"]["gp"][4]
        overflow["mutation"] = dict(site=0x32A8CD-delta, gp=[], words=[[sp-32, 0]])
        redirected = add(b"%c", 1, (0x41,))
        redirected["mutation"] = dict(site=0x32A8A3-delta, gp=[[0,ALTERNATE]])
        cold = add(b"%f", None)
        cold["exit_entry"] = 0x32d68d-delta
        cold["initial_banks"].append(dict(address=methods,hex=image.read(methods,24).hex()))
        for site, width, write, reg, value in (
            (0x32A895, 4, True, 4, GUARD+4),
            (0x32A89C, 4, False, 5, GUARD-8),
            (0x32A8A4, 4, False, 5, GUARD-12),
            (0x32A8BF, 4, True, 4, GUARD+4),
            (0x32A8D5, 1, True, 0, GUARD),
            (0x32A8EB, 4, False, 5, GUARD),
            (0x32A8EC, 4, False, 4, GUARD),
        ):
            row=add(b"AB",None)
            row.update(exit_entry=site-delta, mutation=dict(site=site-delta,gp=[[reg,value]]),
                       fault=dict(instruction=site-delta,address=GUARD,width=width,write=write))
    return rows, normal


def physical(label, folder, execute):
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha(path)==pin
    image = Xbe(path)
    code = _Code(image, ".text")
    new, bounded = ENTRY-delta, 0x32BA80-delta
    dispatcher = _trace(code, new,{new})
    assert tuple(sorted(dispatcher.calls)) == (FLUSH-delta, PARSER-delta)
    assert all(code.at(a-delta).operands[0].imm == c-delta and a+code.at(a-delta).size == b
               for a,b,c in CHILDREN)
    variadic_resume, bounded_resume = 0x32A8C4-delta, 0x32BAAD-delta
    for offset,size in ((0,0x1d), (0x21,8)):
        assert image.read(variadic_resume+offset,size) == image.read(bounded_resume+offset,size)
    assert code.at(bounded_resume+0x1c).operands[0].imm == FLUSH-delta
    if not delta:
        assert code.at(0x1562FE).operands[0].imm == ENTRY
    parser = body(LIVE_SUPPORT.read_text(),"32d258",complete_cfg=True)
    assert digest(parser)==PARSER_SOURCE_PIN
    sites = {int(p,16)-delta for p in re.findall(r"instruction\((0x[0-9a-f]+)u\)",parser[0])}
    roots = {new: set(dispatcher.code), bounded: set(_trace(code,bounded,{bounded}).code)}
    for owner, expected in ((new,LISTINGS[label]), (bounded,BOUNDED_PINS[label][0])):
        listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                          for pc in sorted(roots[owner]))
        assert len(roots[owner])==36 and sha256(listing.encode()).hexdigest()==expected
        sites.update(roots[owner])
    for child, count in zip(ENTRIES,COUNTS,strict=True):
        reachable = _trace(code,child-delta,{child-delta}).code
        assert len(reachable)==count
        sites.update(reachable)
    selected = dict(address_map={}, entries={f"{x:x}":x for x in roots},
                    instruction_map={f"{p:x}":p for p in sorted(sites)})
    image_name = "1.1" if delta else "1.5"
    variadic_rows, variadic_normal = fixtures(profile,image,False)
    bounded_rows, _ = fixtures(profile,image,True)
    rows = [dict(row,id=index) for index,row in enumerate(variadic_rows + bounded_rows)]
    observed = execute(dict(image=image_name,cases=rows),selected,folder/"returns")
    prefixes = {}
    for row, seen in zip(rows, observed["cases"], strict=True):
        if row["expected"] is not None:
            assert seen["exit"]["gp"][0] == row["expected"] & 0xffffffff, (row["id"],seen["exit"]["gp"][0])
        if "mutation" in row:
            assert row["mutation"]["site"] in seen["instructions"]
        if "fault" not in row:
            for at in seen["instructions"]:
                if at in roots[row["entry"]] and at not in prefixes:
                    prefixes[at] = dict(row,exit_entry=at,id=len(rows)+len(prefixes))
    assert prefixes.keys()==roots[new]|roots[bounded], sorted((roots[new]|roots[bounded])-prefixes.keys())
    checkpoints = execute(dict(image=image_name,cases=list(prefixes.values())),selected,folder/"prefixes")
    path = folder/"requests.json"
    path.write_text(json.dumps([*rows,*prefixes.values()],separators=(",",":")))
    return path, observed["cases"]+checkpoints["cases"], dict(
        image_sha256=pin, entry=f"{new:x}", wrapper_sites=len(roots[new]), listing_sha256=LISTINGS[label],
        ordinary_variadic_returns=variadic_normal, live_variadic_mutations=2, genuine_variadic_faults=7,
        cold_dispatch_prefixes=1, bounded_regression_cases=len(bounded_rows), variadic_instruction_prefixes=36,
        bounded_instruction_prefixes=36, original_steps=sum(x["single_stepped_original_instructions"]
            for x in (observed,checkpoints)), original_instruction_patches=observed["original_instruction_patches"])


def generated_driver(scratch):
    extract_bounded_parser(scratch)
    text = replace_once(DRIVER.read_text(),"else if (entry == pc(0x32ba80u)) {",
                        "else if (entry == pc(0x32ba80u) || entry == pc(0x32a895u)) {")
    text = replace_once(text,"format_bounded_buffer<Literal, Image>(state, parse, flush);",
                        """if (entry == pc(0x32a895u))
                format_variadic_buffer<Literal, Image>(state, parse, flush);
            else
                format_bounded_buffer<Literal, Image>(state, parse, flush);""")
    path = scratch/"variadic_formatter_driver.cpp"
    path.write_text(text)
    return path


def tracer_diagnostics(source, script):
    # PUSH [mem] can fault on the read before retiring its otherwise mapped
    # implicit stack store. Pending store metadata is never published.
    return replace_once(source,'check(allow_read_fault&&stores.empty(),"Unexpected original hardware fault");',
        '''if (!allow_read_fault || (fault.at("write").get<bool>() && !stores.empty()))
     throw std::runtime_error("Unexpected original hardware fault at site "+std::to_string(old)+
         " case "+std::to_string(id));'''), script


def linked_public(scratch, execute, compiler):
    from validate_native_crt_parser_emission_binding import PUBLIC_ALLOCATOR_OWNERS, extract_public_owner

    directory = scratch/"linked"
    directory.mkdir()
    profile = PROFILES["tu15"]
    path, pin = profile[:2]
    assert sha(path)==pin
    image = Xbe(path)
    code = _Code(image,".text")
    parser = body(LIVE_SUPPORT.read_text(),"32d258",complete_cfg=True)[0]
    locations = {int(pc,16) for pc in re.findall(r"instruction\((0x[0-9a-f]+)u\)",parser)}
    for address in (PARENT,ENTRY,*ENTRIES,0x3322A0):
        locations.update(_trace(code,address,{address}).code)
    assert image.read(0x45F650,7)==b"%02x%c\0"
    selected = dict(address_map={}, entries={f"{p:x}":p for p in (PARENT,ENTRY)},
                    instruction_map={f"{pc:x}":pc for pc in sorted(locations)})
    variadic, _ = fixtures(profile,image,False)
    rows = [r for r in variadic if "mutation" not in r or r["mutation"]["site"] == 0x32A8CD]
    for identifier in (bytes(12),bytes(range(12)),bytes(range(0xe0,0xec)),bytes([255])*12):
        row = fixture(profile,len(rows),0,0,True)
        sp = row["entry_abi"]["gp"][4]
        images = [
            (0x41f7c8,89),(0x32d9bf,32),(0x46e8e0,4),(0x41fa48,512),(0x45F650,7),
        ]
        banks = [(addr,image.read(addr,size)) for addr,size in images]
        banks.extend(((sp-768,bytes(768)+word(RETURN)+word(INPUT)+bytes(16)),
                      (INPUT,identifier),(0x56E658,bytes(64))))
        row.update(entry=PARENT,expected=0x56E658, identifier=identifier.hex(),
                   initial_banks=[dict(address=p,hex=b.hex()) for p,b in banks])
        rows.append(row)
    rows = [dict(row,id=index) for index,row in enumerate(rows)]
    original = execute(dict(image="1.5",cases=rows),selected,directory/"returns")
    for row, observed in zip(rows,original["cases"],strict=True):
        if row["entry"]==PARENT:
            assert observed["instructions"].count(0x1562FE)==12
            assert observed["instructions"].count(PARSER)==12
            out = next(bank for bank in observed["final_banks"] if bank["address"]==0x56E658)
            assert bytes.fromhex(out["hex"])[:36]==":".join(
                f"{value:02x}" for value in bytes.fromhex(row["identifier"])).encode()+b"\0"
        if row["expected"] is not None:
            assert observed["exit"]["gp"][0]==row["expected"]
    row = next(r for r in rows if r["entry"]==PARENT)
    incoming = [dict(row,id=len(rows),exit_entry=PARSER)]
    prefixes = execute(dict(image="1.5",cases=incoming),selected,directory/"prefixes")
    requests = directory/"requests.json"
    requests.write_text(json.dumps(rows+incoming,separators=(",",":")))
    cohorts = []
    includes = set()
    for literal in (False,True):
        mode = "selected" if literal else "raw"
        per_mode = directory/mode
        per_mode.mkdir()
        aliases = []
        for source, flags in (
            (PROVIDER,("--bind-stock-hostility-children","--bind-file-seek")),
            (LIVE_SUPPORT,("--bind-live-support-native-entries",)),
        ):
            alias = per_mode/source.name
            command = [sys.executable,"-B","tools/specialize_native_operands.py","--source",str(source),
                       "--output",str(alias),*flags]
            if not literal:
                command.append("--without-operand-specialization")
            subprocess.run(command,check=True,capture_output=True,text=True,timeout=300)
            aliases.append(alias.read_text())
        engines, live = aliases
        name = "prepared" if literal else "raw"
        includes.update(re.findall(r'^#include "([^"]+)"',live,re.M))
        live_slice = extract_public_owner(live,literal)
        assert "run_formatter_parser<" in function(live_slice,"run_32d258")
        assert "flush_character<" in function(live_slice,"run_32d0b1")
        live_public_case = function(live,"source_run_physics_live_support_tu15")
        live_flush = "case 0x32d0b1u:run_32d0b1(s);break;"
        assert live_public_case.count(live_flush)==1
        live_slice = replace_once(live_slice,"switch(entry) {","switch(entry) {\n"+live_flush)
        state_start = engines.index("struct LiveState : physics_world_runtime_detail::WorldState {")
        state_end = engines.index("using WorldState=LiveState;",state_start)+len("using WorldState=LiveState;")
        dispatch = function(engines,"dispatch")
        assert dispatch.split("switch(target){")[0].endswith("bool tail){")
        dispatch = re.sub(r"case 0x([0-9a-f]+)u:run_\1\(s\);return;",
                          lambda m:m[0] if m[1] in {"1562d0","32a895"} else "",dispatch)
        assert all(dispatch.count(f"case 0x{p}u:run_{p}(s);return;")==1 for p in ("1562d0","32a895"))
        public = function(engines,"source_run_multiplayer_engines_tu15")
        public = re.sub(r"^case 0x([0-9a-f]+)u:run_\1\(s\);break;\n",
                        lambda m:m[0] if m[1] in {"1562d0","32a895"} else "",public,flags=re.M)
        assert all(public.count(f"case 0x{p}u:run_{p}(s);break;")==1 for p in ("1562d0","32a895"))
        engine_slice = "\n".join((f"namespace bound_engines_{name} {{",
            "using namespace halo2; using namespace halo2::physics_world_runtime_detail;",
            "using frame_misc_harness::sign_extend;",
            engines[state_start:state_end], "static void run_1562d0(WorldState &);",
            "static void run_32a895(WorldState &);", dispatch,
            function(engines,"run_1562d0"),function(engines,"run_32a895"),public,"}"))
        cohorts.append(dict(mode=mode, engine_alias_sha256=sha256(engines.encode()).hexdigest(),
            live_support_alias_sha256=sha256(live.encode()).hexdigest(),
            engine_slice_sha256=sha256(engine_slice.encode()).hexdigest(),
            live_support_slice_sha256=sha256(live_slice.encode()).hexdigest()))
        (directory/(mode+".inc")).write_text(live_slice+"\n"+engine_slice+"\n")

    harness = DRIVER.read_text()
    relevant = ("native_tu15_crt_formatter","native_tu15_crt_parser","native_crt_stack",
                "native_tu15_crt_bounded_formatter","native_tu15_crt_divide","native_tu15_crt_character_conversion",
                "native_tu15_crt_missing_float","native_tu15_crt_exit","native_tu15_crt_descriptor",
                "native_tu15_crt_stream","native_tu15_crt_thread","native_tu15_crt_file",
                "native_process_startup","native_tu15_allocator_owner_dispatch")
    headers = "\n".join(f'#include "{p}"' for p in sorted(includes) if any(k in p for k in relevant))
    harness = replace_once(harness,"#include <nlohmann/json.hpp>",
                           '#include <nlohmann/json.hpp>\n'+headers+'\n#include "raw.inc"\n#include "selected.inc"')
    harness = replace_once(harness,"    const SourcePhysicsContactRecordObserver observe =",'''
    services.required_owner = [&](auto& memory, const auto& call, auto& child, const auto& observe) {
        if (Image != SourcePhysicsContactImage::TitleUpdate15 || call.tail)
            throw std::runtime_error("Invalid public formatter image or tail");
        if ((call.target != 0x32d258u || call.instruction != 0x32a8bfu) &&
            (call.target != 0x32d0b1u || call.instruction != 0x32a8e0u))
            throw std::runtime_error("Unexpected public formatter child " + std::to_string(call.target));
        if (physics_step_detail::r(memory, child.gp[4]) != call.instruction + 5u)
            throw std::runtime_error("Public formatter pushed the wrong retirement PC");
        if constexpr (Literal)
            bound_parser_prepared::source_run_physics_live_support_tu15(
                memory, call.target, child, *child.floating_point, services, observe);
        else
            bound_parser_raw::source_run_physics_live_support_tu15(
                memory, call.target, child, *child.floating_point, services, observe);
    };
    const SourcePhysicsContactRecordObserver observe =''')
    harness = replace_once(harness,"        if (entry == pc(0x32d1cau))",'''
        if (entry == 0x1562d0u || entry == 0x32a895u) {
            try {
                if constexpr (Literal)
                    bound_engines_prepared::source_run_multiplayer_engines_tu15(
                        memory,entry,abi,*abi.floating_point,services,observe);
                else
                    bound_engines_raw::source_run_multiplayer_engines_tu15(
                        memory,entry,abi,*abi.floating_point,services,observe);
            } catch (...) {
                state.load(abi);
                throw;
            }
            state.load(abi);
        } else if (entry == pc(0x32d1cau))''')
    driver = directory/"linked-variadic.cpp"
    driver.write_text(harness)
    binary = directory/"linked-variadic"
    command = [compiler,"-std=c++20","-O2","-fno-fast-math","-ffp-contract=off","-frounding-math",
        "-DHALO2_TEST_NATIVE_FORMATTER_FLUSH","-Isrc","-Iinclude","-Itests",f"-I{directory}",
        str(driver),*PUBLIC_ALLOCATOR_OWNERS,"-o",str(binary)]
    built = subprocess.run(command,capture_output=True,text=True,timeout=280)
    if built.returncode:
        raise ValueError(built.stderr[-8500:])
    return compare(binary,"tu15",requests,original["cases"]+prefixes["cases"]) | dict(
        exact_provider_alias_slices=cohorts, command=command,
        full_game_world_used=False, linked_parents=4, genuine_parent_parser_entries=48,
        independent_wrapper_cases=len(rows)-4, child_entry_prefixes=len(incoming),
        cold_float_boundary=0x32d68d, forced_terminator_flush_routes=1,
        original_steps=original["single_stepped_original_instructions"]+
            prefixes["single_stepped_original_instructions"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report",type=Path,required=True)
    parser.add_argument("--compiler",action="append")
    parser.add_argument("--sanitizers",action="store_true")
    parser.add_argument("--linked-public",action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    inputs = (BOUNDED_HEADER, PROVIDER, LIVE_SUPPORT, DRIVER, Path(__file__), *(ROOT/name for name in (
        "src/physics/runtime/native_crt_stack_store.hpp", "src/physics/runtime/native_tu15_crt_formatter_output.hpp",
        "src/physics/runtime/native_tu15_crt_formatter_flush.hpp", "src/physics/runtime/native_tu15_object_tick.hpp",
        "src/physics/physics_live_world_tu15.cpp", "tools/validate_native_crt_formatter_output.py",
        "tools/validate_native_crt_bounded_utf16.py", "tools/sandbox_first_person_hardware_trace_tu15.cpp")))
    pins = {str(path.relative_to(ROOT)):sha(path) for path in inputs}
    if args.linked_public:
        from validate_native_crt_parser_emission_binding import PUBLIC_ALLOCATOR_OWNERS
        for path in ("tools/native_frame_misc_replacements.py","tools/specialize_native_operands.py",
                     "tools/validate_native_crt_parser_emission_binding.py",*PUBLIC_ALLOCATOR_OWNERS):
            pins[path]=sha(ROOT/path)
    report = dict(passed=False,owned_scratch=str(scratch),inputs=pins,retained_large_artifacts=[],results=[])
    try:
        report["binding_pins"] = source_routes()
        execute,report["tracer_sha256"] = hardware_with_input_controls(scratch,customize=tracer_diagnostics)
        if args.linked_public:
            report["linked_public"] = linked_public(scratch,execute,(args.compiler or ["clang++"])[0])
            assert all(sha(ROOT/path)==pin for path,pin in pins.items())
            report["passed"] = True
            return 0
        driver = generated_driver(scratch)
        with ThreadPoolExecutor(max_workers=2) as pool:
            tasks = {label:pool.submit(physical,label,scratch/label,execute) for label in PROFILES}
            corpus = {label:task.result() for label,task in tasks.items()}
        report["original"] = {label:value[2] for label,value in corpus.items()}
        for compiler in args.compiler or ["g++","clang++"]:
            binary = scratch/("variadic-formatter-"+Path(compiler).name)
            command = [compiler,"-std=c++20","-O2","-fno-fast-math","-ffp-contract=off","-frounding-math",
                "-DHALO2_TEST_NATIVE_FORMATTER_FLUSH","-DHALO2_TEST_BOUNDED_FORMATTER",
                "-Isrc","-Iinclude","-Itests",f"-I{scratch}",str(driver),"-o",str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-omit-frame-pointer"]
            built = subprocess.run(command,capture_output=True,text=True,timeout=240)
            if built.returncode:
                raise ValueError(built.stderr[-6000:])
            report["results"].append(dict(compiler=compiler,command=command,
                profiles={label:compare(binary,label,*value[:2]) for label,value in corpus.items()}))
        assert all(sha(ROOT/path)==pin for path,pin in pins.items())
        report["passed"] = True
    except Exception as error:
        report["error"] = repr(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(report,indent=2,sort_keys=True)+"\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
