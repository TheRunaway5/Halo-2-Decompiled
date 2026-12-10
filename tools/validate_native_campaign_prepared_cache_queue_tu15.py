#!/usr/bin/env python3
"""Verify the production prepared-cache queue with real host workers."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parents[1]
STOCK = {
    'assets/disc/maps/00a_introduction.map': '5093e2f8ef7f0df41c11c6621bac5785a36f78a1cff3b8b2bc6c14b561c02a28',
    'assets/disc/maps/lockout.map': '14c54046f259842bdac765526e7fe2d991369502041647f47db409ce845987a9',
}
SOURCES = (
    'tests/native_campaign_prepared_cache_queue_tu15_tests.cpp',
    'src/campaign/native_campaign_prepared_cache_queue_tu15.cpp',
    'src/physics/native_tu15_arena_data.cpp',
    'src/platform/native_threads.cpp',
    'src/platform/native_synchronization.cpp',
    'src/runtime/source_runtime_cache_tags_tu15.cpp',
    'src/runtime/source_runtime_memory.cpp',
    'src/assets/cache.cpp',
)
HEADERS = (
    'include/halo2/native_campaign_prepared_cache_queue_tu15.hpp',
    'include/halo2/source_runtime_prepared_cache_tag_file.hpp',
    'include/halo2/native_threads.hpp',
    'include/halo2/native_synchronization.hpp',
    'src/campaign/native_campaign_cache_blocking_read_tu15.hpp',
    'src/campaign/native_campaign_cache_read_submission_tu15.hpp',
    'src/campaign/native_campaign_cache_queue_startup_tu15.hpp',
    'src/campaign/native_campaign_cache_queue_drain_tu15.hpp',
    'src/campaign/native_campaign_cache_queue_retirement_tu15.hpp',
    'src/campaign/native_campaign_cache_request_queue_tu15.hpp',
    'src/campaign/native_campaign_cache_read_progress_tu15.hpp',
    'src/campaign/native_campaign_prepared_cache_worker_io_tu15.hpp',
    'src/platform/native_tu15_async_queue_abi.hpp',
    'tools/validate_native_campaign_prepared_cache_queue_tu15.py',
)


def sha(path):
    with (ROOT / path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    pins = {path: sha(path) for path in (*SOURCES, *HEADERS, *STOCK)}
    if any(pins[path] != digest for path, digest in STOCK.items()):
        raise ValueError('Original TU1.5 cache fingerprint differs')
    checks = {}
    sanitizers = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] if args.sanitizers else []
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        command = [compiler, '-std=c++20', '-O1', '-pthread', '-Iinclude', '-Isrc',
                   '-ffp-contract=off', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
                   *sanitizers, *SOURCES, '-lcrypto', '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True, timeout=240)
        output = subprocess.check_output([str(binary), *STOCK], cwd=ROOT, text=True, timeout=30)
        checks[compiler] = {'command': command, 'output': output.splitlines()}
        print(output, end='', flush=True)
    if any(sha(path) != expected for path, expected in pins.items()):
        raise RuntimeError('Prepared cache queue inputs changed during verification')
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(dict(
        passed=True, checks=checks, source_sha256=pins, owned_scratch=str(scratch),
        sanitizers=args.sanitizers, retained_large_artifacts=[]), indent=2) + '\n')


if __name__ == '__main__':
    main()
