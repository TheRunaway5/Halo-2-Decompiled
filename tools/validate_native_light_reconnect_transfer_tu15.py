#!/usr/bin/env python3
"""Compare the full C0F60 caller, its C100F stack pair and the real light factory.

Use tools/run_test.py and the repository's tools Python environment. Produces
only a small JSON report. All input banks and compiler outputs stay in the
owned test directory. Timing excludes general World dispatch in both arms.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess
import sys

import native_object_factory_cases_placement as placement
import validate_native_campaign_script_builtins_tu15 as builtins
import validate_native_object_subtree_tu15 as subtree

ROOT = Path(__file__).resolve().parents[1]
XBE = (Path.home() / '.local/share/halo2-native/imports/halo2-dlc-927a4b262a57/'
       'Halo 2 DLC/content/u5English/default.xbe')
XBE_SHA = '21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd'
TEST = ROOT / 'tests/native_tu15_light_reconnect_transfer_tests.cpp'
WORLD = ROOT / 'src/physics/physics_live_world_tu15.cpp'
UNITS = """src/runtime/source_runtime_memory.cpp
src/runtime/source_runtime_snapshot_bytes.cpp
src/assets/cache_file_snapshot.cpp
src/gameplay/objects/native_object_factory_placement_tu15.cpp
src/gameplay/objects/native_object_factory_attachments_tu15.cpp
src/rendering/effects/source_effect_compiled_symbols_tu15.cpp
src/gameplay/objects/native_object_factory_core_tu15.cpp
src/gameplay/objects/native_object_factory_nodebuild_tu15.cpp
src/gameplay/objects/native_object_factory_havok_tu15.cpp
src/core/native_tu15_data_array_allocate.cpp
src/core/native_tu15_data_array_delete.cpp
src/core/native_tu15_function_curves.cpp
src/core/native_tu15_function_evaluation_extended.cpp
src/core/native_tu15_function_evaluation.cpp
src/core/native_tu15_function_control_point.cpp
src/core/native_tu15_function_power_error.cpp
src/core/native_tu15_function_power_special.cpp
src/gameplay/objects/native_object_factory_nodes_tu15.cpp
src/gameplay/objects/native_object_factory_deviceanim_tu15.cpp
src/physics/native_tu15_object_detachment.cpp
src/physics/native_tu15_object_deletion.cpp""".splitlines()
# UBSan retains dynamic-type metadata for allocator branches even after
# section GC has removed the unused Havok entry points.
SANITIZER_UNITS = ['src/physics/native_tu15_array_allocator.cpp',
                   'src/physics/native_tu15_array_growth.cpp']
COVERAGE = [
    TEST, WORLD, subtree.UNIT, subtree.HEADER, subtree.SYSTEMS, subtree.MACHINE,
    subtree.HELPER, Path(__file__).resolve(), Path(placement.__file__), Path(builtins.__file__),
    ROOT / 'src/physics/runtime/native_tu15_light_reconnect_transfer.hpp',
    ROOT / 'src/physics/runtime/native_tu15_light_reconnect_transfer_kernel.hpp',
    ROOT / 'include/halo2/source_runtime_write_protection.hpp',
    ROOT / 'src/runtime/source_runtime_write_protection.inc',
    *(ROOT / name for name in UNITS)
]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write_references(work, prepared_live=None):
    module = subtree.helper()
    raw = subtree.UNIT.read_text()
    if 'c0f60' not in module.admitted(raw):
        raise ValueError('The authenticated C0F60 body changed')
    body = module.body(raw, 'c0f60')
    original = work / 'subtree'
    original.mkdir()
    (original / 'subtree_c0f60.inc').write_text(body[0] + '\n')
    (original / 'subtree_c0f60_reference.inc').write_text(module.reference(body, 'c0f60'))

    # Preserve the preliminary ready/parent check, light detachment and
    # cluster unlink that precede the C100C reload at the measured callers.
    for owner, pin in {
        'bbd10': '2a6479fe0783ebf937dafb0bd7c8b6f603dda1e36a0f7fdf2feaee61d6225be6',
        'c5250': 'fa140e1e2d5022f43df67990d5e1d2f40dece2fa9e8804a061767eece6451273',
        '1d30f0': '69be1d1961b3d9b2f27785a1c6fd0cec0c8b7fd65d95efb0faa711b8ee5a59ff',
    }.items():
        start = raw.index('static void run_' + owner + '(WorldState &s) {')
        text = raw[start:raw.index('\n}', start) + 2] + '\n'
        if hashlib.sha256(text.encode()).hexdigest() != pin:
            raise ValueError(f'The {owner} preliminary child changed')
        (original / f'subtree_{owner}.inc').write_text(text)

    # Independently instantiate the former adapter. Its ECX push, real
    # required owner and returned register import all precede optimisation.
    header = subtree.HEADER.read_text()
    new = """        keep_node(r);this->gp[ecx]=light;
        if constexpr(!Observed || Literal) {
            if(native_light_reconnect_transfer::reconnect<Observed>(*this,light))return;
        }
        this->push(0xc100eu,this->gp[ecx]);this->call(0xc100fu,0xc1014u,0xc4d30u,second);take_node(r);"""
    if header.count(new) != 1:
        raise ValueError('The attachment boundary changed')
    before = header.replace(new, new.splitlines()[0] + new.splitlines()[-1].strip())
    before = before.replace('native_object_subtree_detail', 'before_object_subtree_detail')
    (work / 'before.hpp').write_text(before)

    # The final LiveSupport pass replaces the earlier bridge. Exercise its
    # published-register owner and the real required callback at C100F.
    observed = """static void run_c0f60(WorldState &s) {
    halo2::native_object_subtree_detail::run_observed_attachment_refresh<true>(s,
        [](auto &active) { run_bbd10(active); },
        [](auto &active) { run_c5250(active); },
        [](auto &active) { active.required(0xc100fu, 0xc4d30u, false); },
        [](auto &active) { run_c3750(active); },
        [](auto &active) { run_c0f60(active); });
}"""
    if prepared_live:
        observed = module.body(prepared_live.read_text(), 'c0f60')[0]
    if hashlib.sha256(observed.encode()).hexdigest() != 'e1983c30fbd84c524b07b9a1ba7963b9436900b01d63dde45d16554678a548b8':
        raise ValueError('Production attachment owner changed')
    (original / 'subtree_c0f60_observed.inc').write_text(observed + '\n')
    (original / 'subtree_c0f60_before.inc').write_text(
        observed.replace('native_object_subtree_detail', 'before_object_subtree_detail') + '\n')

    # Use the complete existing ABI method with its production switch.
    world = WORLD.read_text()

    def method(start, end):
        pos = world.index(start)
        return world[pos:world.index(end, pos) + len(end)] + '\n'

    (work / 'world_light.inc').write_text(
        method('std::uint32_t word(const SourcePhysicsContactMemory&', '\n}') +
        method('    void light_caller_native(', '\n    }'))


def write_samples(work, arguments):
    if digest(arguments.xbe) != XBE_SHA:
        raise ValueError('Expected the original English TU1.5 executable')
    builtins.NEW_DEFAULT = arguments.xbe
    placement.register(builtins)
    rng = random.Random(0xc100f)
    enabled = 0
    timing = (0, 1, 3, 5, 9, 18)
    with (work / 'cases.jsonl').open('w') as cases, (work / 'bench.jsonl').open('w') as bench:
        for i in range(arguments.cases):
            w = builtins.World(rng)
            light, = builtins.TRACK_ARGUMENTS['placement_light']('light_reconnect', w, rng)
            # One separate live object entry and one 8-byte attachment.
            caller = 0x61001000
            w.extra[caller] = bytearray(0x1000)
            header = builtins.RECORDS + 12 * 11
            for at, value in ((header, 0x8400), (header + 8, caller), (caller + 4, 0x10),
                              (caller + 0xc, -1), (caller + 0x10, -1),
                              (caller + 0x11c, (0x200 << 16) | 8), (caller + 0x204, light)):
                w.put(at, value)
            banks = sorted((b for b in w.banks([]) if b['address'] != builtins.STACK),
                           key=lambda b: b['address'])
            for a, b in zip(banks, banks[1:]):
                if a['address'] + len(a['before']) // 2 > b['address']:
                    raise ValueError('Overlapping placement banks')
            row = 0x9100 + 0x110 * (light & 65535)
            flags = struct.unpack_from('<H', w.track, row + 2)[0]
            kind = struct.unpack_from('<H', w.track, 0x7b04)[0]
            marker = bool(flags & 2) and struct.unpack_from('<H', w.track, row + 0x54)[0] != 0xffff
            enabled += bool(flags & 2)
            sample = json.dumps(dict(index=i, banks=banks, light=light, flags=flags,
                                     kind=kind, marker=marker))
            print(sample, file=cases)
            if i in timing:
                print(sample, file=bench)
    return enabled


def compile_harness(work, args):
    options = ['-std=c++20', '-Iinclude', '-Isrc', '-I' + str(work),
               '-fno-fast-math', '-frounding-math', '-ffp-contract=off', '-DNDEBUG',
               '-ffunction-sections', '-fdata-sections', '-pthread']
    if args.sanitizers:
        options.extend(['-O1', '-g0', '-fno-omit-frame-pointer', '-fsanitize=address,undefined',
                        '-fno-sanitize-recover=all'])
    else:
        options.append('-O3')
    objects = []
    for source in UNITS + (SANITIZER_UNITS if args.sanitizers else []):
        obj = work / (Path(source).name + '.o')
        subprocess.run([args.compiler, *options, '-c', source, '-o', obj], cwd=ROOT, check=True)
        objects.append(obj)
    binary = work / 'light-reconnect'
    subprocess.run([args.compiler, *options, '-Wl,--gc-sections', TEST, *objects, '-o', binary],
                   cwd=ROOT, check=True)
    return binary, options


def execute(binary, name, switches=(), arguments=()):
    env = dict(os.environ)
    env.pop('HALO2_REFERENCE_FRAME_LIGHT_RECONNECT', None)
    env.pop('HALO2_VERIFY_OBJECT_SUBTREE', None)
    env.pop('HALO2_NATIVE_FRAME_TICK_STATS', None)
    for key in ('HALO2_REFERENCE_WARM_SCALAR_STORE', 'HALO2_REFERENCE_DIRECT_WRITE_FUSION',
                'HALO2_REFERENCE_WRITE_DISPATCH'):
        env.pop(key, None)
    env.update({s: '1' for s in switches})
    result = subprocess.run([binary, binary.parent / name, *arguments], env=env, cwd=ROOT,
                            text=True, capture_output=True)
    if result.returncode:
        print(result.stderr, file=sys.stderr)
        result.check_returncode()
    return [json.loads(line) for line in result.stdout.splitlines()], result.stderr.splitlines()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--cases', type=int, default=96)
    parser.add_argument('--xbe', type=Path, default=XBE)
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--benchmark', action='store_true')
    parser.add_argument('--rounds', type=int, default=29)
    parser.add_argument('--batch-size', type=int, default=2048)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--prepared-live', type=Path)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run through tools/run_test.py')
    if min(args.cases, args.rounds, args.batch_size) < 1:
        parser.error('Use positive case, round and batch sizes')
    if args.sanitizers and args.benchmark:
        parser.error('Use a separate release run for timings')
    work = Path(os.environ['HALO2_TEST_SCRATCH']) / 'light-reconnect'
    work.mkdir()
    coverage = COVERAGE + ([ROOT / p for p in SANITIZER_UNITS] if args.sanitizers else [])
    hashes = {str(p.relative_to(ROOT)): digest(p) for p in coverage}
    write_references(work, args.prepared_live)
    enabled = write_samples(work, args)
    binary, options = compile_harness(work, args)
    report = dict(executable_sha256=XBE_SHA, sources=hashes, compiler=args.compiler,
                  prepared_sha256=digest(args.prepared_live) if args.prepared_live else None,
                  attachment_sha256=digest(work / 'subtree/subtree_c0f60_observed.inc'),
                  options=[flag.replace(str(work), '$WORK') for flag in options],
                  samples=args.cases, enabled=enabled, command=sys.argv)
    counts = 'HALO2_NATIVE_FRAME_TICK_STATS'
    for mode, switches in [('direct', (counts,)),
                           ('reference', (counts, 'HALO2_REFERENCE_FRAME_LIGHT_RECONNECT')),
                           ('verify', (counts, 'HALO2_VERIFY_OBJECT_SUBTREE')),
                           ('dispatch', (counts, 'HALO2_REFERENCE_WRITE_DISPATCH')),
                           ('scalar', (counts, 'HALO2_REFERENCE_WARM_SCALAR_STORE')),
                           ('fusion', (counts, 'HALO2_REFERENCE_DIRECT_WRITE_FUSION'))]:
        rows, messages = execute(binary, 'cases.jsonl', switches)
        report[mode] = rows[0]
        report[mode + '_diagnostics'] = messages
    if args.benchmark:
        report['timing_ns_per_call'], _ = execute(
            binary, 'bench.jsonl', (), ('timing', str(args.rounds), str(args.batch_size)))
    old, new = report['reference'], report['direct']
    if (any(report[m]['direct'] for m in ('reference', 'verify', 'dispatch', 'scalar', 'fusion')) or
            not new['direct'] or not new['factory_faults'] or
            any(old[k] != new[k] for k in ('cases', 'faults', 'ordered', 'writes', 'translated'))):
        raise ValueError('Control did not match the candidate')
    for p in coverage:
        if digest(p) != hashes[str(p.relative_to(ROOT))]:
            raise ValueError(f'Source changed during validation: {p}')
    report['passed'] = True
    output = json.dumps(report, sort_keys=True, indent=2)
    if args.report:
        args.report.write_text(output + '\n')
    print(output)


if __name__ == '__main__':
    main()
