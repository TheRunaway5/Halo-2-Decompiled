#!/usr/bin/env python3
"""Verify the native checkpoint profile file through distinct process lifetimes."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import selectors
import subprocess


ROOT = Path(__file__).resolve().parents[1]


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def run(command, timeout=30):
    result = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
    if result.returncode:
        raise RuntimeError(f'{command[0]} exited {result.returncode}:\n{result.stdout}{result.stderr}')
    return result.stdout.strip()


def verify_sharing(binary, profile):
    with subprocess.Popen([binary, 'hold', profile], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, text=True) as holder:
        try:
            with selectors.DefaultSelector() as ready:
                ready.register(holder.stdout, selectors.EVENT_READ)
                assert ready.select(10) and holder.stdout.readline().strip() == 'holding real profile file'
            result = run([binary, 'refuse-sharing', profile])
            _, error = holder.communicate('\n', timeout=10)
            if holder.returncode:
                raise RuntimeError(error)
        finally:
            if holder.poll() is None:
                holder.kill()
                holder.wait(timeout=10)
    return result


def verify(binary, scratch):
    profile = scratch / f'{binary.name}-profile'
    profile.mkdir()
    path = profile / 'auxilary.bin'
    created = run([binary, 'create-missing', profile])
    assert path.is_file() and path.stat().st_size == 0
    wrote = run([binary, 'write-fixture', profile])
    expected = digest(path)
    sharing = verify_sharing(binary, profile)
    reopened = run([binary, 'read-after-restart', profile])
    assert digest(path) == expected

    linked = scratch / f'{binary.name}-linked-leaf'
    linked.mkdir()
    linked_path = linked / 'auxilary.bin'
    linked_path.symlink_to(path)
    refused = run([binary, 'refuse-leaf', linked])
    assert linked_path.is_symlink() and digest(path) == expected
    linked_path.unlink()
    linked_path.mkdir()
    assert run([binary, 'refuse-leaf', linked]) == refused and linked_path.is_dir()
    assert not (profile / 'savegame0.bin').exists() and not (profile / 'savegame1.bin').exists()
    return dict(created=created, fixture_writer=wrote, blocked_concurrent_open=sharing, reopened=reopened,
                refused_leaf=refused, retained_bytes=path.stat().st_size, file_sha256=expected)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    sources = [ROOT / path for path in (
        'tools/verify_native_campaign_checkpoint_profile_file_tu15.cpp',
        'src/campaign/ai/native_campaign_checkpoint_profile_file_tu15.cpp',
        'src/campaign/ai/native_campaign_checkpoint_signed_file_tu15.cpp',
        'src/runtime/source_runtime_memory.cpp',
        'src/runtime/source_runtime_snapshot_bytes.cpp',
        'src/assets/cache_file_snapshot.cpp',
    )]
    pinned = sources + [Path(__file__).resolve(), ROOT / 'include/halo2/native_campaign_checkpoint_profile_file_tu15.hpp',
                        ROOT / 'include/halo2/native_campaign_checkpoint_signed_file_tu15.hpp',
                        ROOT / 'include/halo2/confined_file.hpp', ROOT / 'include/halo2/source_runtime_memory.hpp']
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in pinned}
    outcomes = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
             '-pthread', '-I', ROOT / 'include', '-I', ROOT / 'src', *sources, '-o', binary], timeout=120)
        outcomes[compiler] = verify(binary, scratch)
        print(compiler, outcomes[compiler]['reopened'], flush=True)
    assert outcomes['g++'] == outcomes['clang++']
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in pinned}
    report = dict(passed=True, native_process_restart=True, original_profile_filename='auxilary.bin',
                  real_file_and_seek=True, reached_native_worker_signature_boundary=True,
                  signature_or_game_restore_tested=False, fixture_writer_is_test_only=True, production_binding=False,
                  results=outcomes, source_hashes=hashes, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
