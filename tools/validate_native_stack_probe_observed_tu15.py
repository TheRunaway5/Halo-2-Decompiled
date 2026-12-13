#!/usr/bin/env python3
"""Qualify the fully observed native CRT stack probe against unchanged i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import shlex
import struct
import subprocess
import sys

from generate_physics_live_support_tu15 import complete_body
from native_model_marker_lookup_replacements import function
from native_stack_probe_replacements import install_full_stack_probe
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_tu15_crt_descriptor_resize import TARGETS
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, RETURN, fixture


DRIVER = 'tests/native_tu15_stack_probe_observed_tests.cpp'
HEADER = 'src/physics/runtime/native_tu15_stack_probe_observed.hpp'
FAULT = 'tools/observe_native_stack_probe_fault.cpp'
PROVIDERS = {
    'ai_frame': 'src/campaign/ai/source_ai_frame_tu15_generated.cpp',
    'player_departure': 'src/gameplay/units/source_player_departure_tu15_generated.cpp',
    'shadow_frame': 'src/rendering/shadows/source_shadow_frame_tu15_generated.cpp',
}
VEHICLE = 'src/physics/vehicles/physics_vehicle_runtime_generated.cpp'


def run(command, timeout=180):
    result = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
    if result.returncode:
        print(result.stderr[-5500:], file=sys.stderr)
        result.check_returncode()
    return result.stdout


def prepare(scratch, compiler, compile_providers, mapped_vehicle=False):
    def stage(item):
        provider, source, literal = item
        mode = 'literal' if literal else 'raw'
        alias = scratch/mode/Path(source).name
        if provider == 'ai_frame':
            tool = 'tools/native_object_lookup_production.py'
            flags = ['--specialize'] if literal else []
        else:
            tool = 'tools/specialize_native_operands.py'
            flags = ['--bind-full-stack-probe']
            if not literal:
                flags.append('--without-operand-specialization')
        command = [sys.executable, '-B', tool, '--source', source, '--output', alias, *flags]
        run(command)
        text = alias.read_text()
        entry = '326af0' if provider == 'physics_vehicle_runtime' else '32a660'
        admission = json.loads(alias.with_suffix('.operands.json').read_text())['native_full_stack_probe_entries'][entry]
        assert admission['owner'] == provider and admission['literal_callbacks'] == literal and admission['observation_sites'] == 27
        body = function(text, 'run_' + entry)
        tag = 'true' if literal else 'false'
        expected = (f'run_vehicle_probe<{tag}>' if provider == 'physics_vehicle_runtime' else
                    f'run_complete<{tag}, SourcePhysicsContactImage::TitleUpdate15>')
        assert body.count(expected) == 1 and body.count('return') == 0
        assert 'native_frame_misc_reference_32a660' not in text and 'goto L32a678' not in text

        bad = text.replace(body, body.replace(expected, 'unrelated_stack_method'), 1)
        try:
            install_full_stack_probe(Path(source).read_text(), bad, literal=literal)
        except ValueError:
            pass
        else:
            raise AssertionError(f'Invalid compiler input admitted in {provider} {mode}')

        if compile_providers:
            run([compiler, '-std=c++20', '-fsyntax-only', '-fno-fast-math', '-Isrc', '-Iinclude', alias], timeout=240)
        return f'{provider}_{mode}', body, dict(admission, compiler_input_sha256=sha256(alias.read_bytes()).hexdigest(),
                                               full_provider_syntax_checked=compile_providers)

    providers = {'physics_vehicle_runtime': VEHICLE} if mapped_vehicle else PROVIDERS
    variants = [(owner, source, literal) for owner, source in providers.items() for literal in (False, True)]
    with ThreadPoolExecutor(2) as pool:
        staged = list(pool.map(stage, variants))
    (scratch/'stack_probe_observed_copies.inc').write_text('\n'.join(
        f'namespace {name} {{\nusing halo2::SourcePhysicsContactImage;\n'
        'using halo2::physics_world_runtime_detail::WorldState;\n'+body.replace('VehicleState &s', 'WorldState &s')+
        '\n}\n' for name, body, _ in staged))
    return {name: report for name, _, report in staged}


def row(index, entry, size, stack=0x61218000, stop=RETURN):
    inputs = fixture(index, entry, size, 0x9c7fc19a)
    sp = stack + (index % 8 if stack == 0x61218000 else 0)
    g = inputs['entry_abi']['gp']
    g[0], g[4] = size, sp
    rng = random.Random(0x32a660+index)
    # Contiguous backed words also retain the intermediate probes of every
    # crossed page and the original stack word at the relocated return.
    start = sp-max(16, size+12)
    bank = rng.randbytes(sp-start) + struct.pack('<I', RETURN) + rng.randbytes(16)
    inputs.update(exit_entry=stop, initial_banks=[dict(address=start, hex=bank.hex())])
    return inputs


def mutation_reference(original, event, hardware, path):
    boundary, = hardware([dict(original, exit_entry=event['site'])], path+'-prefix')['cases']
    state = dict(boundary['exit'], gp=list(boundary['exit']['gp']), fs_base=original['entry_abi']['fs_base'])
    state['gp'][event['register']] = event['value']
    continued, = hardware([dict(original, entry=event['site'], entry_abi=state,
                               initial_banks=boundary['final_banks'])], path+'-resume')['cases']
    for key in ('instructions', 'writes'):
        continued[key] = boundary[key]+continued[key]
    return continued


def fault_original(code, directory, tool, sites, prefixes):
    # A read-only page separates memory validation from architectural PUSH
    # retirement at both stack writes. The scalar read uses an unmapped page.
    source = directory/'fault.s'
    script = directory/'fault.ld'
    obj = directory/'fault.o'
    binary = directory/'fault'
    sections = []
    for site in sites:
        ins = code.at(site)
        sections.append((site, ','.join(hex(byte) for byte in ins.bytes)))
    source.write_text('''.code32
.global _start
.section .setup,"ax"
_start:
    movl $125,%eax
    movl $0x61214000,%ebx
    movl $4096,%ecx
    movl $1,%edx
    int $0x80
    test %eax,%eax
    jnz 1f
    int3
1:  xorl %ebx,%ebx
    movl $1,%eax
    int $0x80
.section .readonly,"aw"
.space 4096
'''+''.join(f'.section .fault{n},"ax"\n.byte {data}\n' for n, (_, data) in enumerate(sections)))
    script.write_text('ENTRY(_start)\nSECTIONS { .setup 0x200000 : { *(.setup) }\n' + ''.join(
        f'.fault{n} 0x{site:x} : {{ *(.fault{n}) }}\n' for n, (site, _) in enumerate(sections))+
        '.readonly 0x61214000 : { *(.readonly) }\n/DISCARD/ : { *(.note*) }\n}\n')
    run(['as', '--32', source, '-o', obj])
    run(['ld', '-melf_i386', '-T', script, obj, '-o', binary])
    packets = []
    for result, addr, error in prefixes:
        eax, ecx, _, _, esp, _, _, _ = result['exit']['gp']
        eflags = result['exit']['eflags']
        args = [result['exit_entry'], eax, ecx, esp, eflags, addr, error]
        actual = json.loads(run([tool, binary, *(hex(value) for value in args)]))
        assert actual[:4] == args[:4] and actual[4] & 0xcd5 == eflags & 0xcd5 and actual[5] == error
        packets.append(dict(instruction=hex(args[0]), physical_fault_address=hex(addr), physical_esp=hex(esp),
                            signal='SIGSEGV', signal_code=error))
    return packets


def compare(actual, reference, mode, tag):
    for key in ABI_KEYS:
        assert actual[key] == reference['exit'][key], (tag, key, actual[key], reference['exit'][key])
    assert actual['final_banks'] == reference['final_banks'], (tag, 'final banks')
    if mode != 'no-store-observer':
        assert actual['writes'] == reference['writes'], (tag, 'writes')


def verify(label, directory, binary, fault_tool, mapped_vehicle=False):
    directory.mkdir()
    path, image_hash, delta, _ = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == image_hash
    code = _Code(Xbe(path), '.text')
    entry, count, listing_pin = TARGETS[label][3]
    sites = sorted(complete_body(code, entry).code)
    original = [code.at(pc) for pc in sites]
    listing = ''.join(f'{i.address:08x} {i.bytes.hex()} {i.mnemonic} {i.op_str}\n' for i in original)
    assert len(sites) == count and sha256(listing.encode()).hexdigest() == listing_pin

    def hardware(rows, name):
        paired = dict(address_map={}, entries={f'{r["entry"]:x}':r['entry'] for r in rows},
                      instruction_map={f'{pc:x}':pc for pc in sites})
        return execute(dict(image='1.5' if label == 'tu15' else '1.1', cases=rows), paired, directory/name)

    returns = [row(n, entry, size) for n, size in enumerate((0, 1, 2, 4, 7, 15, 0xffe, 0xfff, 0x1000, 0x1001,
                                                             0x1008, 0x1fff, 0x2000, 0x2001, 0x3101, 0x7101))]
    physical = hardware(returns, 'returns')
    prefixes = {}
    for request, result in zip(returns, physical['cases'], strict=True):
        for site in result['instructions']:
            if site not in prefixes:
                prefixes[site] = dict(request, id=100+len(prefixes), exit_entry=site)
    assert set(prefixes) == set(sites)
    physical_prefixes = hardware(list(prefixes.values()), 'prefixes')['cases']

    mutations = [dict(returns[0], id=200, mutation=dict(site=entry, register=0, value=8, occurrence=1)),
                 dict(returns[8], id=201, mutation=dict(site=0x32a679-delta, register=1, value=0xb0312046, occurrence=1))]
    # The first fixture needs backed storage for the altered reservation.
    mutation_rows = [mutation_reference(r, r['mutation'], hardware, f'mutation-{r["id"]}') for r in mutations]

    requests = [*returns, *prefixes.values(), *mutations]
    reference = [*physical['cases'], *physical_prefixes, *mutation_rows]
    modes = ['cursor', 'uncallbacked']
    requests.extend(dict(r, mode=mode) for mode in modes for r in returns)
    reference.extend(physical['cases']*len(modes))

    # Store-fault input is still retained and readable by the optional store
    # observer. The hardware executes the failing instruction as well.
    small_sp, large_sp = 0x61214080, 0x61215000
    fault_rows = [row(300, entry, 8, small_sp, 0x32a677-delta),
                  row(301, entry, 0x1000, large_sp, 0x32a679-delta),
                  row(302, entry, 8, 0x61216000, 0x32a672-delta)]
    specs = [('blocked_write', small_sp-8, 2), ('blocked_write', large_sp-4, 2),
             ('blocked_read', 0x61215ffc, 1)]
    fault_prefixes = hardware(fault_rows, 'fault-prefixes')['cases']
    fault_packets = fault_original(code, directory, fault_tool, [r['exit_entry'] for r in fault_rows],
                                   [(r, address, error) for r, (_, address, error) in zip(fault_prefixes, specs, strict=True)])
    for request, expected, (kind, address, _) in zip(fault_rows, fault_prefixes, specs, strict=True):
        for mode in ('full', 'no-store-observer'):
            requests.append(dict(request, **{kind:address}, mode=mode))
            reference.append(dict(expected, instructions=[*expected['instructions'], expected['exit_entry']]))

    if mapped_vehicle and label == 'tu15':
        # The vehicle provider publishes MapPack11 PCs with either image.
        # Physical comparisons still execute the actual TU1.5 instructions.
        for request in requests:
            if request['exit_entry'] in sites:
                request['exit_entry'] -= 0x3b70
            if 'mutation' in request:
                request['mutation'] = dict(request['mutation'], site=request['mutation']['site']-0x3b70)
        reference = [dict(expected, instructions=[pc-0x3b70 for pc in expected['instructions']],
            writes=[dict(event, instruction=event['instruction']-0x3b70) for event in expected['writes']])
            for expected in reference]
    input_file = directory/'requests.json'
    input_file.write_text(json.dumps(requests,separators=(',', ':')))
    providers = (['physics_vehicle_runtime'] if mapped_vehicle else
                 ['kernel', *PROVIDERS] if label == 'tu15' else ['kernel'])
    for provider in providers:
        results = json.loads(run([binary, label, provider, input_file]))
        for request, expected, (raw, literal) in zip(requests, reference, results, strict=True):
            mode = request.get('mode', 'full')
            tag = label, provider, request['id'], mode
            for actual in (raw, literal):
                compare(actual, expected, mode, tag)
            if mode == 'uncallbacked':
                assert raw['instructions'] == literal['instructions'] == []
            elif mode == 'cursor':
                expect_raw = expected['instructions'] if provider == 'kernel' or (mapped_vehicle and label == 'mappack11') else []
                assert raw['instructions'] == expect_raw and not literal['instructions'], tag
                assert raw['position'] == literal['position'] == expected['instructions'][-1], tag
            else:
                assert raw == literal and raw['instructions'] == expected['instructions'], tag
    return dict(image_sha256=image_hash, original_source_sites=count, original_instruction_listing_sha256=listing_pin,
                initial_returns=len(returns), before_instruction_prefixes=len(physical_prefixes), live_mutations=len(mutations),
                case_comparisons_per_provider=2*len(requests), providers=providers, real_fault_packets=fault_packets,
                original_instruction_patches=physical['original_instruction_patches'], backend=physical['oracle_backend'])


def link_vehicle_public(build, scratch, compiler, sanitizer_flags):
    rule = run(['ninja', '-C', build, '-t', 'commands', 'physics_vehicle_runtime_tests']).splitlines()[-1]
    archive_names = [name for name in shlex.split(rule) if name.endswith('.a')]
    assert archive_names[0] == 'libhalo2_physics_vehicle_runtime.a'
    dependencies = [build / name for name in archive_names[1:]]
    pins = {str(path): sha256(path.read_bytes()).hexdigest() for path in dependencies}
    binaries = {}
    for mode in ('raw', 'literal'):
        alias = scratch / mode / Path(VEHICLE).name
        binary = scratch / f'vehicle-public-{mode}'
        run([*compiler, *sanitizer_flags, '-ffp-contract=off', '-frounding-math', '-pthread',
             '-Isrc', '-Iinclude', '-Itests', '-DHALO2_STACK_PROBE_TEST_VEHICLE_PUBLIC',
             DRIVER, alias, *dependencies, '-o', binary])
        binaries[mode] = binary
    assert all(sha256(Path(path).read_bytes()).hexdigest() == pin for path, pin in pins.items())
    return binaries, dict(replaced_archive=archive_names[0], unchanged_dependencies_sha256=pins)


def verify_vehicle_parent(label, directory, binaries):
    path, image_hash, _, _ = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == image_hash
    code = _Code(Xbe(path), '.text')
    tu = label == 'tu15'
    parent, call, continuation = ((0xf2340, 0xf2345, 0xf234a) if tu else (0xf1420, 0xf1425, 0xf142a))
    entry, _, _ = TARGETS[label][3]
    start, invoke = code.at(parent), code.at(call)
    assert bytes(start.bytes) == bytes.fromhex('b884190000')
    assert invoke.mnemonic == 'call' and tuple(op.imm for op in invoke.operands) == (entry,)
    assert call + invoke.size == continuation
    child_sites = sorted(complete_body(code, entry).code)
    trace_sites = [parent, call, continuation, *child_sites]
    canonical = dict(zip(trace_sites, [0xf1420, 0xf1425, 0xf142a,
                                      *(pc - (0x3b70 if tu else 0) for pc in child_sites)], strict=True))

    def hardware(rows, name):
        paired = dict(address_map={}, entries={f'{r["entry"]:x}': r['entry'] for r in rows},
                      instruction_map={f'{pc:x}': pc for pc in trace_sites})
        return execute(dict(image='1.5' if tu else '1.1', cases=rows), paired, directory / name)

    parents = [row(index, parent, 0x1988, 0x61218000 + alignment, continuation)
               for index, alignment in enumerate((0, 1, 2, 3, 4, 7, 15, 31, 0x7fa, 0xfff))]
    direct = [row(20 + index, entry, length) for index, length in
              enumerate((0, 1, 0xfff, 0x1000, 0x1001, 0x1984, 0x3101))]
    seeds = hardware([*parents, *direct], 'normal')
    seen = {}
    for request, result in zip(parents, seeds['cases'][:len(parents)], strict=True):
        for site in result['instructions']:
            if site not in seen:
                seen[site] = dict(request, id=100 + len(seen), exit_entry=site)
    assert (parent in seen and call in seen and entry in seen and len(seen) > 15)
    prefixes = hardware(list(seen.values()), 'prefixes')['cases']
    requests = [dict(request, canonical_entry=(0xf1420 if request['entry'] == parent else 0x326af0),
                     exit_entry=canonical.get(request['exit_entry'], request['exit_entry']))
                for request in [*parents, *direct, *seen.values()]]
    input_file = directory / 'requests.json'
    input_file.write_text(json.dumps(requests, separators=(',', ':')))
    original = [*seeds['cases'], *prefixes]
    for mode, binary in binaries.items():
        actual = json.loads(run([binary, label, 'vehicle-public', input_file]))
        for request, observed, expected in zip(requests, actual, original, strict=True):
            mapped = dict(expected, writes=[dict(event, instruction=canonical[event['instruction']])
                                           for event in expected['writes']])
            tag = label, mode, request['id']
            compare(observed, mapped, 'full', tag)
            original_sites = [canonical[pc] for pc in expected['instructions']]
            assert observed['instructions'] == original_sites, (
                tag, [hex(pc) for pc in observed['instructions']], [hex(pc) for pc in original_sites])
    return dict(image_sha256=image_hash, parent=f'{parent:x}', child=f'{entry:x}',
                continuation=f'{continuation:x}', parent_boundary_cases=len(parents),
                public_probe_returns=len(direct), before_instruction_prefixes=len(prefixes),
                comparisons=len(requests)*len(binaries), original_instruction_patches=seeds['original_instruction_patches'],
                backend=seeds['oracle_backend'])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler', default='clang++')
    p.add_argument('--sanitizers', action='store_true')
    p.add_argument('--compile-providers', action='store_true')
    p.add_argument('--mapped-vehicle', action='store_true')
    p.add_argument('--vehicle-public-build', type=Path)
    p.add_argument('--report', required=True, type=Path)
    args = p.parse_args()
    if args.vehicle_public_build and not args.mapped_vehicle:
        p.error('--vehicle-public-build requires --mapped-vehicle')
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        p.error('Run through tools/run_test.py')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[])
    sources = (DRIVER, HEADER, FAULT, __file__, 'src/physics/runtime/native_crt_stack_store.hpp',
               'tools/native_stack_probe_replacements.py', 'tools/native_object_lookup_production.py',
               'tools/specialize_native_operands.py', 'cmake/NativeOperandSpecialization.cmake',
               *((VEHICLE,) if args.mapped_vehicle else PROVIDERS.values()))
    report['source_sha256'] = {str(name):sha256(Path(name).read_bytes()).hexdigest() for name in sources}
    args.report.parent.mkdir(parents=True, exist_ok=True)
    try:
        report['binding'] = prepare(scratch, args.compiler, args.compile_providers, args.mapped_vehicle)
        compiler = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math']
        sanitizer_flags = (['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
                           if args.sanitizers else [])
        if args.vehicle_public_build:
            binaries, report['link'] = link_vehicle_public(
                args.vehicle_public_build.resolve(), scratch, compiler, sanitizer_flags)
            with ThreadPoolExecutor(2) as pool:
                jobs = {label: pool.submit(verify_vehicle_parent, label, scratch/label, binaries) for label in PROFILES}
                report['images'] = {label: job.result() for label, job in jobs.items()}
            report['passed'] = True
            return
        binary, fault = scratch/'stack-probe', scratch/'fault-observer'
        command = [*compiler, '-Isrc', '-Iinclude', '-Itests', '-I'+str(scratch), '-DHALO2_STACK_PROBE_TEST_BOUND_COPIES',
                   DRIVER, '-o', binary, *sanitizer_flags]
        report['compile_command'] = [str(token) for token in command]
        if args.mapped_vehicle:
            command.append('-DHALO2_STACK_PROBE_TEST_VEHICLE')
        run(command)
        run([*compiler, FAULT, '-o', fault])
        with ThreadPoolExecutor(2) as pool:
            jobs = {label:pool.submit(verify, label, scratch/label, binary, fault, args.mapped_vehicle) for label in PROFILES}
            report['images'] = {label:job.result() for label, job in jobs.items()}
        report['passed'] = True
    except BaseException as error:
        report['error'] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')


if __name__ == '__main__':
    main()
