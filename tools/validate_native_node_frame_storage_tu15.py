#!/usr/bin/env python3
"""Check BF0C0, BFF20 and BF050 storage against eager owners, faults and poisoned recycled locals."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import select
import statistics
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
OWNER = 'src/gameplay/objects/native_object_factory_nodebuild_tu15.cpp'
NODES = 'src/gameplay/objects/native_object_factory_nodes_tu15.cpp'
TEST = 'tests/native_tu15_node_frame_storage_tests.cpp'
REFERENCE = 'HALO2_REFERENCE_NODE_FRAME_STORAGE'
STATS = 'HALO2_NATIVE_FRAME_TICK_STATS'


def clean():
    return {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def measure(exes, cpu, rounds):
    """Alternate the worker order and the site order in every round."""
    workers = {}
    buckets = {}
    try:
        for name, exe in exes.items():
            env = clean()
            if name == 'eager':
                env[REFERENCE] = '1'
            command = [str(exe), 'time']
            if cpu is not None:
                command = ['taskset', '-c', str(cpu), *command]
            workers[name] = subprocess.Popen(command, env=env, text=True, stdin=subprocess.PIPE,
                                             stdout=subprocess.PIPE)
        for n in range(rounds + 1):
            owners = ('matrices', 'bounds', 'root', 'root_four_children')
            order_by_site = range(len(owners))
            for site in (order_by_site if n % 2 else reversed(order_by_site)):
                label = owners[site]
                bucket = buckets.setdefault(label, {name: [] for name in workers})
                order = list(workers)
                pivot = n % len(order)
                order = order[pivot:] + order[:pivot]
                if (n // len(order)) % 2:
                    order.reverse()
                for name in order:
                    worker = workers[name]
                    count = 8192
                    print(count, site, file=worker.stdin, flush=True)
                    if not select.select([worker.stdout], [], [], 30)[0]:
                        raise TimeoutError('Missing node timing')
                    elapsed = int(worker.stdout.readline())
                    if elapsed <= 0:
                        raise RuntimeError('Unexpected node clock')
                    if n:
                        bucket[name].append(elapsed / count)
        for worker in workers.values():
            worker.stdin.close()
            if worker.wait(timeout=30):
                raise RuntimeError('Node worker failed')
    finally:
        for worker in workers.values():
            if worker.poll() is None:
                worker.kill()
                worker.wait()
            worker.stdin.close()
            worker.stdout.close()
    for row in buckets.values():
        row['median_ns'] = {name: statistics.median(row[name]) for name in workers}
        for name in workers.keys() - {'direct'}:
            savings = [x-y for x, y in zip(row[name], row['direct'], strict=True)]
            row[name + '_paired_saving_ns'] = statistics.quantiles(savings, n=4, method='inclusive')
            row[name + '_faster_pairs'] = sum(s > 0 for s in savings)
    return buckets


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='g++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--report', type=Path)
    parser.add_argument('--rounds', type=int, default=0, help='Paired samples, zero disables measurement')
    parser.add_argument('--cpu', type=int, help='Pin the measurement workers to one executor')
    parser.add_argument('--previous-owner', type=Path, help='Compare exact owner traces with the prior eager factory')
    args = parser.parse_args()
    if args.rounds < 0 or (args.rounds and (args.rounds < 4 or args.sanitizers)):
        parser.error('Use four or more rounds in Release only')
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        flags = ['-std=c++20', '-O2' if args.sanitizers else '-O3', '-Werror', '-Warray-bounds',
                 '-fno-fast-math', '-ffp-contract=off',
                 '-frounding-math', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
                 '-Iinclude', '-Isrc', '-Isrc/gameplay/objects']
        if args.sanitizers:
            flags.extend(['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'])
        sources = (OWNER, NODES, TEST, 'src/gameplay/objects/native_object_factory_tu15_internal.hpp',
                   'include/halo2/native_object_factory_nodebuild_tu15.hpp',
                   'src/gameplay/objects/native_tu15_frame_node_chain.hpp',
                   'src/gameplay/objects/native_tu15_frame_codec.hpp',
                   'src/campaign/scripting/native_campaign_script_fp_tu15.hpp',
                   'include/halo2/physics_contact_record.hpp', 'include/halo2/detail/physics_scalar_memory.hpp',
                   'src/physics/runtime/native_tu15_matrix_leaves.hpp', 'tools/' + Path(__file__).name)
        pins = {name: sha(ROOT / name) for name in sources}
        report = dict(source_sha256=pins, compiler_commands=[], scratch=temporary,
                      sanitizers=args.sanitizers, retained_large_artifacts=[])
        report['compiler'] = subprocess.check_output([args.compiler, '--version'], text=True).splitlines()[0]

        def build(name, extra=()):
            binary = work / name
            cmd = [args.compiler, *extra, *flags, TEST, NODES, '-o', str(binary)]
            subprocess.run(cmd, cwd=ROOT, check=True, timeout=180)
            report['compiler_commands'].append(cmd)
            return binary

        current = build('current')
        for mode in ('direct', 'eager'):
            env = clean()
            env[STATS] = '1'
            if mode == 'eager':
                env[REFERENCE] = '1'
            result = subprocess.run([current], cwd=work, env=env, capture_output=True, text=True, timeout=120)
            if result.returncode:
                raise RuntimeError(mode + ' failed: ' + result.stderr[-1800:])
            fields = ('consumers', 'consumer_stops', 'row_checks', 'faults', 'nested', 'owners', 'accesses', 'stores')
            counters = dict(zip(fields, map(int, result.stdout.split()), strict=True))
            if not all(counters.values()):
                raise ValueError('Incomplete frame checks')
            report[mode] = counters
            eager = re.search(r'^Native eager node storage: unchanged=(\d+) matrices=(\d+) bounds=(\d+) '
                              r'rebuilds=(\d+) consumers=(\d+) initialized=(\d+)\n', result.stderr, re.MULTILINE)
            if not eager:
                raise ValueError('Missing eager node storage counts')
            other, matrices, bounds, rebuilds, consumers, initialized = map(int, eager.groups())
            # Each owner comparison has a default-constructed control. The
            # eager scratch fixture adds three nested frames and twelve reuses.
            # Constructor counts include stops before the owner's normal exit.
            expected = (749, 610, 863) if mode == 'eager' else (0, 0, 0)
            if (other != counters['owners'] + counters['consumers'] + 15 or (matrices, bounds, rebuilds) != expected or
                    consumers != (counters['consumers'] if mode == 'eager' else 0) or
                    counters['consumer_stops'] + 40 != counters['consumers'] or
                    initialized != 16384 * (other + sum(expected) + consumers) or
                    (mode == 'eager' and sum(expected) != counters['owners'])):
                raise ValueError('Incorrect eager frame initialization accounting')
            report.setdefault('eager_storage', {})[mode] = dict(unchanged=other, matrices=matrices,
                bounds=bounds, rebuilds=rebuilds, consumers=consumers, initialized=initialized)
            remaining = result.stderr[:eager.start()] + result.stderr[eager.end():]
            if mode == 'direct':
                consumers = re.search(r'^Native consumer node storage: deferred=(\d+) updates=(\d+) '
                    r'rebuilds=(\d+) states=(\d+) products=(\d+) initialized=(\d+) full=(\d+)\n',
                    remaining, re.MULTILINE)
                if not consumers:
                    raise ValueError('Missing consumer storage accounting ' + result.stderr[-400:])
                counts = list(map(int, consumers.groups()))
                if (min(counts[:5]) <= 0 or sum(counts[:5]) != counters['consumers']
                        or not 0 < counts[-2] < counts[-1] or counts[-2] % 256 or
                        counts[-1] != 16384 * counters['consumers']):
                    raise ValueError('Incorrect consumer storage counts ' + str(counts))
                report['consumer_storage'] = dict(zip(('deferred', 'updates', 'rebuilds', 'states',
                    'products', 'initialized', 'full'), counts, strict=True))
                remaining = remaining[:consumers.start()] + remaining[consumers.end():]
                match = re.fullmatch(r'Native node storage: matrices=(\d+) bounds=(\d+) initialized=(\d+) full=(\d+)\n'
                                     r'Native rebuild storage: calls=(\d+) initialized=(\d+) full=(\d+)\n',
                                     remaining)
                if not match:
                    raise ValueError('Missing node storage counters: ' + result.stderr[-400:])
                a, b, n, total, trees, first, extent = map(int, match.groups())
                if a != 256 or b != 256 or n != 192 * 256 or total != 16384 * (a + b):
                    raise ValueError('Incorrect materialized storage extent')
                if trees != 32 or first != 256 * trees or extent != 16384 * trees:
                    raise ValueError('Incorrect rebuild storage extent')
                report['statistics'] = dict(matrices=a, bounds=b, initialized=n, full=total)
                report['rebuild_storage'] = dict(calls=trees, initialized=first, full=extent)
            elif remaining or counters != report['direct']:
                raise ValueError('Eager storage mismatched')
        if args.previous_owner:
            original = args.previous_owner.read_bytes()
            if b'Storage::on_access' in original or b'locals_{};' not in original:
                parser.error('Expected the earlier eager-only factory')
            owner = work / OWNER
            owner.parent.mkdir(parents=True)
            owner.write_bytes(original)
            report['previous_sha256'] = sha(owner)
            previous = build('previous', ['-I' + str(work / 'src'), '-DLEGACY_NODE_FACTORY'])

            def trace(exe):
                return subprocess.check_output([exe, 'trace'], cwd=work, env=clean(), timeout=120)

            expected = trace(previous)
            if len(expected) < 12 * report['direct']['accesses'] or expected != trace(current):
                raise ValueError('Prior factory ordered owner trace mismatch')
            report['owner_trace'] = dict(bytes=len(expected), sha256=hashlib.sha256(expected).hexdigest(),
                                         scope='Owner results, FP controls and status, ordered bank events including faults')
        if args.rounds:
            # Exclude the private storage fixtures from both timing programs.
            timed = build('timed', ['-DLEGACY_NODE_FACTORY'])
            workers = dict(direct=timed, eager=timed)
            if args.previous_owner:
                workers['previous'] = previous
            timings = measure(workers, args.cpu, args.rounds)
            report['benchmark'] = dict(ns_per_call=timings, cpu=args.cpu, clock='CLOCK_THREAD_CPUTIME_ID',
                                       rounds=args.rounds, repetitions=8192,
                                       scope='Direct-page inputs. BF0C0, BFF20, BF050 alone or with four children. '
                                             'Paired savings are control minus on-access initialization.')
        if any(sha(ROOT / name) != value for name, value in pins.items()):
            raise ValueError('Storage source changed during the proof')
    report['passed'] = True
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({key: report[key] for key in ('direct', 'statistics', 'rebuild_storage')}))


if __name__ == '__main__':
    main()
