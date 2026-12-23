#!/usr/bin/env python3
"""Time C0756 in a real World linked to an existing Release build, without rendering."""
import argparse
import contextlib
import hashlib
import json
import os
from pathlib import Path
import re
import select
import shlex
import statistics
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TEST = 'tests/native_tu15_light_scalar_world_tests.cpp'
SOURCES = ('src/physics/physics_live_world_tu15.cpp', 'src/rendering/shadows/native_tu15_function_scale.hpp',
           'src/rendering/shadows/native_tu15_light_scalar_transfer.hpp',
           'src/rendering/shadows/native_tu15_light_scalar_transfer_kernel.hpp',
           'src/gameplay/objects/native_tu15_object_scalar_transfer.hpp',
           'src/physics/runtime/native_tu15_attachment_schedule.hpp',
           'include/halo2/source_runtime_write_protection.hpp',
           'src/runtime/source_runtime_write_protection.inc', 'src/runtime/source_runtime_memory.cpp')
REFERENCE = 'HALO2_REFERENCE_OBJECT_SCALAR_TRANSFER'
STATS = 'HALO2_NATIVE_FRAME_TICK_STATS'


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def command(build, binary):
    # Reuse the frame test's actual options and archive order without giving
    # a private link any dependency or output file in the borrowed build.
    ninja = (build / 'build.ninja').read_text()
    cache = (build / 'CMakeCache.txt').read_text()
    source = Path(re.search(r'^CMAKE_HOME_DIRECTORY:INTERNAL=(.*)$', cache, re.M)[1])
    compiler = re.search(r'^CMAKE_CXX_COMPILER:FILEPATH=(.*)$', cache, re.M)[1]

    def field(target, key):
        block = re.search(r'^build ' + re.escape(target) + r': .*\n(?:  [^\n]*\n)+', ninja, re.M)[0]
        return shlex.split(re.search('^  ' + key + r' = (.*)$', block, re.M)[1])

    target = 'physics_native_frame_tu15_tests'
    unit = f'CMakeFiles/{target}.dir/tests/{target}.cpp.o'
    flags = field(unit, 'FLAGS')
    libraries = field(target, 'LINK_LIBRARIES')
    if '-O3' not in flags or 'libhalo2_systems.a' not in libraries:
        raise ValueError('Expected an existing Release build with halo2_systems')
    return source, [compiler, *flags, *field(unit, 'INCLUDES'), str(ROOT / TEST), '-o', str(binary), *libraries]


class Worker:
    def __init__(self, directory, args, mode, diagnostic):
        name = mode + ('-diagnostic' if diagnostic else '')
        self.error = directory / (name + '.log')
        self.mode = mode
        self.diagnostic = diagnostic
        self.calls = self.active = 0
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        env.update(TMPDIR=str(directory), XDG_CACHE_HOME=str(directory / 'cache'))
        if diagnostic:
            env[STATS] = '1'
        if mode == 'ordinary':
            env[REFERENCE] = '1'
        cmd = [str(directory / 'check'), str(args.map), str(directory / name)]
        if args.cpu is not None:
            cmd = ['taskset', '-c', str(args.cpu), *cmd]
        with self.error.open('w') as log:
            self.process = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=log,
                                            text=True, env=env, cwd=directory)

    def receive(self):
        if not select.select([self.process.stdout], [], [], 90)[0]:
            raise TimeoutError('World timing fixture timeout')
        line = self.process.stdout.readline()
        if not line:
            raise RuntimeError('World timing fixture stopped: ' + self.error.read_text()[-2200:])
        return line.strip()

    def sample(self, repeats, rows, named):
        print(repeats, rows, named, file=self.process.stdin, flush=True)
        elapsed, scale = map(int, self.receive().split())
        if scale != (0 if named and rows % 2 else 0x3f000000) or elapsed <= 0:
            raise ValueError('Wrong 41A56 result or clock')
        # Each timed block first makes one checked warm-up call.
        self.calls += (repeats + 1) * rows * named
        self.active += (repeats + 1) * (rows // 2) * named
        return elapsed / (repeats * rows)

    def finish(self):
        self.process.stdin.close()
        if self.process.wait(timeout=60):
            raise RuntimeError('World teardown failed: ' + self.error.read_text()[-2200:])
        log = self.error.read_text()
        owner = re.search(r'\[light-callers site\] c0756 x(\d+)', log)
        native = re.search(r'\[light-callers final\] native=(\d+)', log)
        if not owner or not native or int(owner[1]) != self.calls or int(native[1]) != self.calls:
            raise RuntimeError('Incomplete World light calls: ' + log[-2200:])
        match = re.search(r'Native light scalar: calls=(\d+) active=(\d+) policy=(\d+) arguments=(\d+) '
                          r'writes=(\d+) faults=(\d+)', log)
        if self.diagnostic and self.mode == 'direct':
            if not match or list(map(int, match.groups())) != [self.calls, self.active, 0, 0, 0, 0]:
                raise RuntimeError('Typed light route refused: ' + log[-2200:])
        elif match:
            raise RuntimeError('Unexpected diagnostic or direct invocation')
        return dict(world_native=self.calls, route=match[0] if match else None)

    def close(self):
        if self.process.poll() is None:
            self.process.kill()
            self.process.wait()
        self.process.stdin.close()
        self.process.stdout.close()


def run(directory, args, diagnostic):
    modes = ['ordinary', 'direct']
    samples, proof = {}, {}
    with contextlib.ExitStack() as resources:
        workers = {}
        for mode in modes:
            worker = Worker(directory, args, mode, diagnostic)
            resources.callback(worker.close)
            ready = worker.receive().split()
            if ready != ['ready', str(0x30005b2), str(0x40005b3)]:
                raise ValueError('Unexpected MCC object namespace: ' + ' '.join(ready))
            workers[mode] = worker
        for n in range(1 if diagnostic else args.rounds):
            order = [(1, 1), (16, 1), (16, 0)]
            for rows, named in order if n % 2 else order[::-1]:
                count = 2 if diagnostic else 4096 // rows
                bucket = samples.setdefault(f'{rows}_' + ('named' if named else 'control'),
                                             {mode: [] for mode in modes})
                for mode in modes if n % 2 else modes[::-1]:
                    bucket[mode].append(workers[mode].sample(count, rows, named))
        for mode in modes:
            proof[mode] = workers[mode].finish()
    if not diagnostic:
        for bucket in samples.values():
            differences = [x-y for x, y in zip(bucket['ordinary'], bucket['direct'], strict=True)]
            bucket['median_ns'] = {mode: statistics.median(bucket[mode]) for mode in modes}
            bucket['median_paired_saving_ns'] = statistics.median(differences)
            bucket['faster_pairs'] = sum(d > 0 for d in differences)
        # Separate a broad scheduling/frequency shift from the difference
        # specific to C0756 at the same number of attachment rows.
        named, control = samples['16_named'], samples['16_control']
        net = [(a-b)-(c-d) for a, b, c, d in zip(named['ordinary'], named['direct'],
                                                 control['ordinary'], control['direct'], strict=True)]
        named['median_control_adjusted_saving_ns'] = statistics.median(net)
        named['control_adjusted_faster_pairs'] = sum(d > 0 for d in net)
        proof['ns_per_attachment'] = samples
    return proof


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--frame-report', type=Path, help='Verify halo2_<report stem> before linking')
    parser.add_argument('--map', type=Path, required=True)
    parser.add_argument('--cpu', type=int)
    parser.add_argument('--rounds', type=int, default=13)
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    args.map = args.map.resolve(strict=True)
    args.build = args.build.resolve(strict=True)
    if args.rounds < 1:
        parser.error('Supply a positive number of rounds')
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        directory = Path(work)
        source, cmd = command(args.build, directory / 'check')
        frame = None
        if args.frame_report:
            receipt = json.loads(args.frame_report.read_text())
            exe = args.build / ('halo2_' + args.frame_report.stem)
            if receipt['status'] != 0 or sha(exe) != receipt['sha256']:
                raise ValueError('Build receipt differs from the requested frozen engine')
            frame = dict(name=exe.name, sha256=receipt['sha256'])
        report = dict(source_sha256={p: sha(source / p) for p in SOURCES},
                      frame=frame,
                      fixture_sha256=sha(ROOT / TEST), tool_sha256=sha(Path(__file__)),
                      build_ninja_sha256=sha(args.build / 'build.ninja'), compiler_command=cmd,
                      scratch=work, retained_large_artifacts=[], cpu=args.cpu, rounds=args.rounds,
                      clock='CLOCK_THREAD_CPUTIME_ID',
                      map=args.map.name, map_sha256=sha(args.map), reference=REFERENCE,
                      scope='CPU-only synthetic attachment rows in a live MCC World. Each row calls BAD60 '
                            'and C0700. Named rows also call the real BCB70 factory via World or typed transfer.')
        subprocess.run(cmd, cwd=args.build, env={**os.environ, 'TMPDIR': work}, timeout=180, check=True)
        report['diagnostic'] = run(directory, args, True)
        report['timed'] = run(directory, args, False)
        if report['source_sha256'] != {p: sha(source / p) for p in SOURCES}:
            raise ValueError('Borrowed sources changed during the World comparison')
        report['passed'] = True
        if args.report:
            args.report.parent.mkdir(parents=True, exist_ok=True)
            args.report.write_text(json.dumps(report, indent=2) + '\n')
        for name, bucket in report['timed']['ns_per_attachment'].items():
            print(name, bucket['median_ns'], bucket['median_paired_saving_ns'], bucket['faster_pairs'])


if __name__ == '__main__':
    main()
