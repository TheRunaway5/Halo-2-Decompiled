#!/usr/bin/env python3
"""Qualify the signing heap frames and audit title-key provenance without exporting keys."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess

from validate_native_campaign_ai_save_timer_tu15 import digest, run
from validate_native_campaign_cache_blocking_read_tu15 import put, step, word
from validate_native_campaign_cache_header_validation_tu15 import run_until
from validate_native_campaign_cache_signature_lifecycle_tu15 import (
    HEAP, HEAP_BYTES, KERNEL_BASE, TAG, bootstrap_heap, kernel_bytes, key_provenance, set_fs, words,
)
from validate_native_campaign_menu_local_users_tu15 import (
    NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, RETURN, ROOT, STACK, Xbe, _Code,
)

ALLOCATE, RELEASE = 0x2DE70E, 0x2DEE89
ALLOCATE_CALL, RELEASE_CALL = 0x2DB434, 0x2DB448


def key_audit(image):
    kernel = kernel_bytes(image)
    provenance = key_provenance(image, kernel)
    export_table = struct.unpack_from('<I', kernel, 0x2dc)[0]
    assert struct.unpack_from('<I', kernel, export_table + 4 * (340 - 1))[0] + KERNEL_BASE == 0x8002f955
    certificate = provenance['certificate']
    signing_at = certificate + 0xc0
    assert signing_at == provenance['certificate_signature_input'][0]
    assert provenance['kernel_export_addresses'][325] == 0x8003b118
    selection = json.loads((ROOT / 'gameplay-runtime-selection.json').read_text())
    runtime = ROOT / selection['runtime']
    observed = digest(runtime)
    assert observed == selection['runtime_sha256']
    names = sorted(path.name for path in runtime.parent.glob('*.json'))
    assert not any('key' in field.lower() or 'certificate' in field.lower() for field in selection)
    # Only report whether the published slots are initialized. Key bytes,
    # key hashes and partly derived values never leave this process.
    return dict(title_id=struct.unpack_from('<I', image.data, certificate - image.base + 8)[0],
        title_input_present=any(image.data[signing_at - image.base:signing_at - image.base + 16]),
        kernel_root_initialized=any(kernel[0x8003aff8 - KERNEL_BASE:0x8003b008 - KERNEL_BASE]),
        current_title_export_initialized=any(kernel[0x8003b118 - KERNEL_BASE:0x8003b128 - KERNEL_BASE]),
        certificate=hex(certificate), certificate_input=hex(signing_at), certificate_input_bytes=16,
        loader_call=hex(0x8002eda2), derivation_owner=hex(0x8002ed4b), hmac_call=hex(0x8002ed67),
        kernel_root_address=hex(0x8003aff8), export_ordinal=325, kernel_export_address=hex(0x8003b118),
        title_import_address=hex(0x41b744), selected_runtime=str(runtime.relative_to(ROOT)), selected_runtime_sha256=observed,
        installed_metadata_names=names, installed_key_field_present=False)


def inspect_block(cpu, pointer):
    block = pointer - 0x10
    units, _, segment_index, flags, unused, _ = struct.unpack('<HHBBBB', cpu.read(block, 8))
    assert pointer % 16 == 0 and flags & 9 == 1 and units * 16 - unused == 0x7c
    segment = word(cpu, HEAP + 0x60 + 4 * segment_index)
    assert word(cpu, HEAP + 0x10) == 0xeeffeeff and word(cpu, segment + 0x10) == 0xffeeffee
    assert word(cpu, segment + 0x18) == HEAP and word(cpu, segment + 0x28) <= block
    assert block + units * 16 <= word(cpu, segment + 0x2c)
    return dict(header_units=units, busy_flags=flags, unused=unused, segment=segment_index,
        segment_relative_offset=segment - HEAP)


def invoke_tagged(cpu, code, allocate, arg):
    entry, owner, site, join = (0x12280, ALLOCATE, ALLOCATE_CALL, 0x2db439) if allocate else (
        0x122c0, RELEASE, RELEASE_CALL, 0x2db44d)
    cpu.write(STACK, words(RETURN, arg, TAG))
    cpu.prepare(entry, STACK, {})
    regs = cpu.registers()
    while regs.rip != owner:
        current = regs.rip
        regs = step(cpu, regs, code)
    assert current == site and struct.unpack('<4I', cpu.read(regs.rsp, 16)) == (join, HEAP, 0, arg)
    entered_sp = regs.rsp
    if not allocate:
        for target, continuation in ((0x32a6e4, 0x2dee95), (0x32a71f, 0x2df064)):
            helper = run_until(cpu, target)
            assert word(cpu, helper.rsp) == continuation
    regs = run_until(cpu, join)
    assert regs.rsp == entered_sp + 16
    provider_return = int(regs.rax)
    regs = run_until(cpu, RETURN)
    assert regs.rsp == STACK + 12
    if allocate:
        assert regs.rax == provider_return
    else:
        assert provider_return & 255 == 1 and regs.rax == 0
    return int(regs.rax)


def physical_reference(image, scratch):
    code = _Code(image, '.text')
    with OriginalAudioCpu(image, scratch / 'original-signing-heap', 0x027f, 0x1f80, [(HEAP, HEAP_BYTES)]) as cpu:
        set_fs(cpu)
        bootstrap_heap(cpu, code)
        first = invoke_tagged(cpu, code, True, 0x7c)
        first_metadata = inspect_block(cpu, first)
        second = invoke_tagged(cpu, code, True, 0x7c)
        second_metadata = inspect_block(cpu, second)
        assert first != second
        assert invoke_tagged(cpu, code, False, first) == 0
        assert not (cpu.read(first - 0xb, 1)[0] & 1)
        assert invoke_tagged(cpu, code, True, 0x7c) == first
        assert invoke_tagged(cpu, code, False, second) == invoke_tagged(cpu, code, False, first) == 0
    return dict(first=first, second=second, first_metadata=first_metadata, second_metadata=second_metadata,
        tagged_operations=6, original_allocation_without_replay=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--archives', type=Path, default=ROOT / 'build')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_signing_heap_tu15.cpp'
    comparator = ROOT / 'tools/compare_native_campaign_checkpoint_signing_heap_tu15.cpp'
    current_process = tuple(ROOT / path for path in (
        'src/platform/source_process_heap_platform.cpp', 'src/platform/source_process_heap_runtime_generated.cpp',
        'src/platform/source_heap_growth_tu15_generated.cpp', 'src/physics/runtime/physics_world_runtime_generated.cpp',
        'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp', 'src/physics/physics_platform_call.cpp',
        'src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_image.cpp',
    ))
    proof = (source, comparator, Path(__file__).resolve(), *current_process,
        ROOT / 'include/halo2/native_campaign_checkpoint_signing_heap_tu15.hpp',
        ROOT / 'include/halo2/physics_contact_runtime.hpp', ROOT / 'include/halo2/source_runtime_memory.hpp',
        ROOT / 'src/campaign/native_campaign_cache_signature_lifecycle_tu15.hpp', ROOT / 'tools/original_audio_cpu.py',
        ROOT / 'tools/validate_native_campaign_cache_signature_lifecycle_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    image = Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    key = key_audit(image)
    reference = physical_reference(image, scratch)
    fixture = scratch / 'heap-metadata.json'
    fixture.write_text(json.dumps(reference))

    # Retained libraries are support only. Compile the live heap interfaces
    # and their process-service ABI from the exact current source cohort.
    def compile_owner(path):
        artifact = scratch / f'{path.stem}.o'
        command = ['g++', '-std=c++20', '-O0', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', '-c', path, '-o', artifact]
        result = subprocess.run(command, text=True, capture_output=True, timeout=360)
        if result.returncode:
            raise RuntimeError(f'Current heap source {path.name}: {result.stderr[-5000:]}')
        return artifact

    with ThreadPoolExecutor(max_workers=2) as pool:
        objects = list(pool.map(compile_owner, current_process))
    archives = sorted(path for path in args.archives.resolve().glob('libhalo2_*.a') if '.weapon-' not in path.name)
    assert archives
    binary, link_map = scratch / 'compare', scratch / 'link.map'
    run(['g++', '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
        '-I', ROOT / 'include', '-I', ROOT / 'src', source, comparator, *objects, '-o', binary,
        f'-Wl,-Map,{link_map}', '-Wl,--start-group', *archives, '-Wl,--end-group', '-pthread', '-lz', '-lzstd', '-lcrypto', '-ldl'])
    linked = sorted({Path(path) for path in re.findall(r'^(/[^\s(]+libhalo2_[^\s(]+\.a)\(', link_map.read_text(), re.M)})
    assert linked and set(linked).issubset(archives)
    dependency_pins = {str(path.relative_to(ROOT)): digest(path) for path in linked}
    result = subprocess.run([binary, NEW_DEFAULT, fixture], capture_output=True, text=True, timeout=90)
    if result.returncode:
        if result.returncode < 0:
            debug = subprocess.run(['gdb', '-batch', '-ex', 'set print frame-arguments none', '-ex', 'run',
                '-ex', 'bt 12', '--args', binary, NEW_DEFAULT, fixture], text=True, capture_output=True, timeout=30)
            print(debug.stdout[-4000:], flush=True)
        raise RuntimeError(f'Source heap diagnostic exited {result.returncode}: {result.stdout}{result.stderr}')
    output = result.stdout.strip()
    print(output, flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert dependency_pins == {str(path.relative_to(ROOT)): digest(path) for path in linked}
    report = dict(passed=True, image_sha256=NEW_PIN, key_provenance=key, physical_heap_metadata=reference,
        source_backed_diagnostic=output, recompiled_heap_source_count=len(objects),
        linked_archive_sha256=dependency_pins, source_hashes=hashes,
        no_key_material_exported=True, production_binding=False, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
