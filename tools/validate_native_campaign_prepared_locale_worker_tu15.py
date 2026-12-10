#!/usr/bin/env python3
"""Compare native prepared locale reads through the real cache worker."""

import argparse
from contextlib import ExitStack
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from validate_native_campaign_locale_loader_tu15 import (
    BINDING, FILES, JOIN, KERNEL_BASE, NEW_DEFAULT, NEW_PIN, PHYSICAL, RAM, ROOM, ROOT,
    OriginalAudioCpu, Xbe, _Code, authenticate, authored_locale, capture, initialize_queue,
    kernel_bytes, set_fs, source_pins as loader_pins,
)
from validate_native_campaign_prepared_cache_queue_tu15 import HEADERS, SOURCES, sha


TEST = 'tests/native_campaign_prepared_locale_worker_tu15_tests.cpp'
INPUTS = ('prepared_07b', 'prepared_lockout', 'prepared_shared')
SCENARIOS = (
    ('high-charity', 'prepared_07b', 'prepared_07b', 3, 3),
    ('lockout-shared', 'prepared_lockout', 'prepared_shared', 3, 0),
)


def fixture(name, active, source, active_slot, file_slot, descriptor, original, provenance):
    reads = [dict(read, file_slot=file_slot, file=FILES[source][0]) for read in original['reads']]
    protection_frames = [edge['args'] for edge in original['calls'] if edge['owner'] == 0x2db4ca]
    assert len(reads) == len(protection_frames) == 2 and all(row['success'] for row in reads)
    overlap = (reads[0]['offset'] & 0x3fffffff) + reads[0]['transferred'] - (reads[1]['offset'] & 0x3fffffff)
    assert tuple(row['offset'] >> 30 for row in reads) == ((0, 0) if active_slot == file_slot else (2, 2))
    return dict(name=name, provenance=provenance, active_slot=active_slot, active_file=FILES[active][0], overlap=max(0, overlap),
                descriptor=struct.unpack('<7I', descriptor), reads=reads, return_site=JOIN, protections=protection_frames,
                original_ordered_stores=[pc for pc, *_ in original['stores']
                                         if pc in (0x1a9e28, 0x1a9e4c, 0x1a9e98, 0x1a9eb9, 0x1a9ed6)])


def mixed_fixture(local, shared):
    # Both physically observed index banks reserve 0x5000 bytes. This lets
    # the original shared string destination carry across the controlled mix.
    assert local['protections'][0] == shared['protections'][0]
    assert local['original_ordered_stores'] == shared['original_ordered_stores']
    descriptor = list(local['descriptor'])
    for field in (3, 5):
        descriptor[field] = shared['descriptor'][field]
    return dict(local, name='controlled-local-then-shared', provenance='controlled-selector-mix', overlap=0,
                descriptor=descriptor, reads=[local['reads'][0], shared['reads'][1]],
                protections=[local['protections'][0], shared['protections'][1]])


def originals(scratch):
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    kernel = kernel_bytes(image)
    authenticate(image, code, kernel)
    with ExitStack() as opened:
        files = {key: opened.enter_context((ROOT / FILES[key][0]).open('rb')) for key in INPUTS}
        for key in INPUTS:
            assert hashlib.file_digest(files[key], 'sha256').hexdigest() == FILES[key][1]
        cpu = opened.enter_context(OriginalAudioCpu(image, scratch / 'locale-original.elf', 0x27f, 0x1f80,
                                     extra_declared_regions=[(RAM, ROOM), (KERNEL_BASE, len(kernel))]))
        cpu.write(KERNEL_BASE, kernel)
        set_fs(cpu)
        queue = initialize_queue(cpu, code)
        fixtures = []
        for name, active, source, active_slot, file_slot in SCENARIOS:
            original = capture(cpu, code, kernel, queue, files, source, source, (PHYSICAL, PHYSICAL + ROOM), False)
            datum, descriptor = authored_locale(files[source])
            if active != source:
                assert authored_locale(files[active]) == (datum, None)
            row = fixture(name, active, source, active_slot, file_slot, descriptor, original, 'authored')
            assert row['overlap'] == (0x100 if active == source else 0)
            assert len(original['protections']) == 2
            fixtures.append(row)
        fixtures.append(mixed_fixture(*fixtures))

        source = 'prepared_07b'
        zero = capture(cpu, code, kernel, queue, files, 'zero-length', source, (PHYSICAL, PHYSICAL + ROOM), True)
        _, descriptor = authored_locale(files[source])
        declared = bytearray(descriptor)
        struct.pack_into('<2I', declared, 8, 0, 0)
        assert not zero['protections'] and all(row['transferred'] == 0 for row in zero['reads'])
        fixtures.append(fixture('controlled-zero-length', source, source, 3, 3, declared, zero, 'controlled-zero-length'))
        for key in INPUTS:
            files[key].seek(0)
            assert hashlib.file_digest(files[key], 'sha256').hexdigest() == FILES[key][1]
    return fixtures


def sources():
    pins = loader_pins()
    paths = (TEST, str(Path(__file__).resolve().relative_to(ROOT)), *SOURCES[1:], *HEADERS,
             'include/halo2/source_runtime_memory.hpp', 'include/halo2/source_runtime_cache_tags.hpp')
    pins.update({name: sha(name) for name in paths})
    return pins


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    pins = sources()
    cases = originals(scratch)
    inputs = scratch / 'original-locale-outcomes.json'
    inputs.write_text(json.dumps(cases, separators=(',', ':')))
    bound = scratch / Path(BINDING).name
    subprocess.run(['python3', '-B', 'tools/specialize_native_operands.py', '--source', BINDING,
                    '--output', str(bound)], stdout=subprocess.DEVNULL, cwd=ROOT, check=True)
    assert 'native_campaign_locale_loader_tu15::LocaleLoader(s,provider).run();' in bound.read_text()
    checks = {}
    sanitizers = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] if args.sanitizers else []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O1', '-pthread', '-Iinclude', '-Isrc', '-fno-fast-math',
                   '-ffp-contract=off', '-frounding-math', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
                   *sanitizers, TEST, str(bound), *SOURCES[1:], '-lcrypto', '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True, timeout=160)
        output = subprocess.check_output([str(binary), str(inputs)], cwd=ROOT, text=True, timeout=30)
        checks[compiler] = {'command': command, 'output': output.splitlines()}
        print(output, end='', flush=True)
    assert pins == sources()
    result = dict(passed=True, original_sha256=NEW_PIN, original_instructions_patched=False,
                  original_gameplay_results_replayed_in_native=False,
                  original_input_pins={FILES[key][0]: FILES[key][1] for key in INPUTS},
                  source_sha256=pins, specialized_binding_sha256=hashlib.sha256(bound.read_bytes()).hexdigest(),
                  checks=checks, cases=cases, sanitizers=args.sanitizers,
                  owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    main()
