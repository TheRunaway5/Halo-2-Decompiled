#!/usr/bin/env python3
"""Reconcile paired frame runs, caller data, initialized bytes and dispatch coverage.

Run on two copies of the same route set. One uses a checked release and the
accounting runtime. The other uses the accounting runtime for both roles and
records the caller's return state before the validation workspace is removed.
"""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re

from native_execution_report import decoded_dispatch_links, observe_registers
from validate_local_presentation_world import frame_transfer_checks, transfer_totals

PHASES = {'move', 'update', 'effects', 'late', 'command', 'display', 'placement'}
OUTPUTS = ('gpu', 'script_sha256', 'state_sha256', 'states', 'banks', 'endpoint',
           'image_sha256', 'audio_sha256', 'mixes')
STORAGE = ('node_storage', 'consumer_node_storage', 'rebuild_storage')
DISPATCH = ('required_calls', 'stack_accesses', 'stack_operands')
COUNTS = ('measured', 'reading', 'viewing', 'return_reads', 'near_reads',
          'return_views', 'near_views', 'scalar_reading', 'return_scalars', 'near_scalars')


def require(condition, context):
    if not condition:
        raise ValueError(context)


def is_digest(value):
    return isinstance(value, str) and bool(re.fullmatch('[0-9a-f]{64}', value))


def natural(value):
    return type(value) is int and value >= 0


def dispatch(loop):
    required = loop['required_calls']
    for site, target, tail, entries in required['rows']:
        require(all(natural(v) for v in (site, target, tail, entries)) and tail in (0, 1)
                and 0 < site < 2**32 and 0 < target < 2**32 and entries, 'Invalid dispatch row')
    totals = transfer_totals(loop)
    return {key: totals[key] for key in COUNTS}


def compare_links(released, serial, direct):
    groups = {'released': released, 'serial': serial, 'direct': direct}
    present = {k for k, frame in groups.items() if 'dispatch_links' in frame}
    if not present:
        return {}
    require(present == groups.keys(), 'Mixed dispatcher identity coverage')
    paths = {}
    for key, frame in groups.items():
        calls = {tuple(r[:3]): r[3] for r in frame['required_calls']['rows']}
        paths[key] = decoded_dispatch_links(frame, calls)
    require(paths['released'] == paths['direct'], 'Changed dispatcher identities on replay')
    return {k: {field: groups[k]['dispatch_links'][field] for field in ('arrivals', 'children')}
            for k in ('serial', 'direct')}


def compare_registers(released, serial, direct):
    """Require matching accounting intervals. The serial control has its own routes."""
    data = {}
    for role, loop in (('released', released), ('serial', serial), ('direct', direct)):
        calls = {tuple(r[:3]): r[3] for r in loop['required_calls']['rows']}
        summary = {}
        observe_registers(loop, calls, summary)
        if summary['registers_available']:
            data[role] = loop['register_changes']
    if not data:
        return {}
    require(len(data) == 3, 'Mixed register coverage between controls')
    require(data['released']['rows'] == data['direct']['rows'], 'Changed register counts on replay')
    histograms = [row.get('byte_rows') for row in data.values()]
    if any(rows is not None for rows in histograms):
        require(all(rows is not None for rows in histograms), 'Mixed register byte coverage between controls')
        require(data['released']['byte_rows'] == data['direct']['byte_rows'],
                'Changed register byte masks on replay')
    lanes = [row.get('lane_rows') for row in data.values()]
    if any(rows is not None for rows in lanes):
        require(all(rows is not None for rows in lanes), 'Mixed register lane coverage between controls')
        require(data['released']['lane_rows'] == data['direct']['lane_rows'],
                'Changed register lane masks on replay')
    return {role: data[role]['totals'] for role in ('serial', 'direct')}


def compare_storage(reference, actual):
    eager = reference['eager_node_storage']
    groups = {key: actual[key] for key in STORAGE}
    require(not any(actual['eager_node_storage'].values()), 'Unexamined eager storage')
    require(not reference['consumer_node_storage'], 'Direct consumer enabled in control')
    checks = frame_transfer_checks(dict(groups, eager_node_storage=eager))
    require(checks.get('eager_node_storage') and all(checks.get(k) for k in STORAGE),
            'Missing or inconsistent node storage')
    normal, consumer, rebuild = (groups[k] for k in STORAGE)
    callers = {key: consumer[key] for key in ('deferred', 'updates', 'rebuilds', 'states', 'products')}
    require(normal['matrices'] == eager['matrices'] and normal['bounds'] == eager['bounds']
            and rebuild['calls'] == eager['rebuilds'] and sum(callers.values()) == eager['consumers']
            and eager['unchanged'] == 0, 'Changed node work between reference and direct path')
    require(sum(g['full'] for g in groups.values()) == eager['initialized'], 'Lost node frame')
    return dict(caller_counts=callers, initialized=sum(g['initialized'] for g in groups.values()),
                full=eager['initialized'], consumer_initialized=consumer['initialized'],
                consumer_full=consumer['full'])


def compare_caller(control, actual, matches):
    require(matches.get('pair_caller_count') and matches.get('pair_caller_bytes'),
            'Missing ordered caller comparison')
    first, second = (role['pair_returns'] for role in (control, actual))
    for row in (first, second):
        require(natural(row['calls']) and natural(row['direct']) and row['bytes_per_call'] == 29
                and is_digest(row['sha256']) and 'first_difference' not in row,
                'Invalid pair return receipt')
    typed = actual['pair_simplex']
    calls, inputs, policy = (typed.get(k, 0) for k in ('calls', 'inputs', 'policy'))
    require(all(natural(v) for v in (calls, inputs, policy)) and not typed.get('faults')
            and first['direct'] == 0 and second['direct'] == calls
            and first['calls'] == second['calls'] == calls + inputs + policy, 'Wrong return count')
    # The first word in each raw record identifies the selected path. The
    # validator compares the remaining words in order while both files exist.
    require((first['sha256'] != second['sha256']) == bool(calls), 'Inconsistent direct marker')
    return dict(pairs=first['calls'], direct_pairs=calls, checked_pairs=inputs + policy,
                caller_bytes=29 * first['calls'])


def native_loop(run):
    execution = run['execution']
    loop = execution['frame_loop']
    require(execution['passed'] and loop['passed'] and set(loop['active_phases']) == PHASES
            and not loop['translated_owners'] and loop['translated_statements'] == 0
            and not any(loop['unmarked'].values())
            and loop['totals']['literal_statements'] == loop['native_service_observations']['literal_statements'],
            'Incomplete native frame interval')
    return loop


def cache_samples(run, enabled):
    evidence = 'cache_clock' in run or 'cache_clock' in run['checks']
    requested = run.get('environment', {}).get('HALO2_REFERENCE_FRAME_CACHE_CLOCK')
    if not enabled:
        require(not evidence and requested is None, 'Unreported cache clock override')
        return None
    clock = run.get('cache_clock', {})
    steps, reads = clock.get('steps'), clock.get('reads')
    require(requested == '1' and run['checks'].get('cache_clock') is True and
            natural(steps) and natural(reads) and 0 < steps <= reads <= 2 * steps and
            steps == run.get('endpoint', {}).get('tick'),
            'Incomplete cache clock samples')
    return dict(steps=steps, reads=reads)


def compare_case(external, pair, *, reference_cache_clock=False):
    require(all(pair['matches'].get(k) for k in ('observed_control', 'observed_eager_storage',
                'reference_cull_work', 'reference_shadow_fp')), 'Inactive same-executable control')
    for case in (external, pair):
        require(case['passed'] and all(case['matches'].values()) and
                all(case['matches'].get(k) for k in ('script', 'device', 'gameplay', 'endpoint',
                                                     'commands', 'image', 'audio')), 'Unmatched route')
        require([r['role'] for r in case['runs']] == ['serial', 'isolated'], 'Missing role')
        require(all(r['exit_code'] == 0 and r['checks'] and all(r['checks'].values())
                    for r in case['runs']), 'Incomplete run evidence')
    reference, isolated = external['runs']
    serial, actual = pair['runs']
    samples = cache_samples(reference, reference_cache_clock)
    for run in (isolated, serial, actual):
        require(cache_samples(run, reference_cache_clock) == samples, 'Different replay clock samples')
    require(external['case'] == pair['case'], 'Changed route definition')
    for field in OUTPUTS:
        require(all(run[field] == reference[field] for run in (isolated, serial, actual)),
                f'Output changed between controls ({field})')
    require(all(is_digest(reference[k]) for k in ('script_sha256', 'state_sha256', 'image_sha256'))
            and is_digest(reference['banks']['sha256']) and reference['endpoint'] and reference['gpu'],
            'Missing output digest')
    require(natural(reference['mixes']) and (is_digest(reference['audio_sha256'])
            if reference['mixes'] else reference['audio_sha256'] is None), 'Invalid audio digest')

    before = compare_storage(reference, isolated)
    after = compare_storage(serial, actual)
    require(before == after, 'Replayed node storage changed')
    require(reference['eager_node_storage'] == serial['eager_node_storage']
            and all(isolated[k] == actual[k] for k in STORAGE), 'Replayed node owners changed')
    returns = compare_caller(serial, actual, pair['matches'])
    control = serial['serial_execution']
    require({'command', 'display'} <= set(control['active_phases']), 'Incomplete serial frame interval')
    released, direct = native_loop(isolated), native_loop(actual)
    require(all(released[k] == direct[k] for k in DISPATCH), 'Dispatcher routes changed on replay')
    require(isolated['pipeline']['frames'] == actual['pipeline']['frames'] > 0, 'Changed display cadence')
    dispatches = {key: dispatch(loop) for key, loop in (('serial', control), ('direct', direct))}
    for run in (isolated, actual):
        fields = run['render_fields']
        require(not any(fields[k] for k in ('journal_frames', 'undo_writes', 'undo_bytes')),
                'Unexpected render pose rollback')
    return dict(storage=after, dispatch=dispatches, returns=returns, cache_clock=samples,
                registers=compare_registers(released, control, direct),
                links=compare_links(released, control, direct),
                register_bytes='byte_rows' in direct.get('register_changes', {}),
                register_lanes='lane_rows' in direct.get('register_changes', {}),
                cadence=dict(states=actual['states'], displays=actual['pipeline']['frames'], mixes=actual['mixes']),
                calls=dict(translated_control=control['translated_statements'],
                           translated_direct=direct['translated_statements'],
                           service_control_run=released['native_service_observations']['entries'],
                           service_direct_run=direct['native_service_observations']['entries']))


def read_report(path, same_binary):
    raw = path.read_bytes()
    data = json.loads(raw)
    require(data.get('passed') and data.get('inputs_unchanged') and data.get('require_independent')
            and data.get('require_native_execution') and data.get('require_native_frame')
            and data.get('on_demand_poses') and data.get('same_binary') is same_binary
            and data['cases'] and set(data['requested']) == set(data['cases'])
            and len(data['requested']) == len(data['cases']), f'Incomplete report {path.name}')
    require(all(is_digest(v) for v in data['input_sha256'].values()), 'Invalid input hash')
    return data, hashlib.sha256(raw).hexdigest()


def number_totals(rows):
    sums = Counter()
    for row in rows:
        for key, value in row.items():
            if type(value) is int:
                sums[key] += value
    return dict(sums)


def audit(pairs, expected, *, require_registers=False, require_links=False, require_bytes=False,
          require_lanes=False):
    sources, cases, inputs, executables = {}, {}, {}, {}
    reference_clock = None
    for release_file, paired_file in pairs:
        release, first = read_report(release_file, False)
        paired, second = read_report(paired_file, True)
        require(release['requested'] == paired['requested'], 'Route order differs')
        for path, sha, data in ((release_file, first, release), (paired_file, second, paired)):
            require(path.name not in sources, f'Duplicate report {path.name}')
            sources[path.name] = sha
            mode = data.get('reference_cache_clock', False)
            if reference_clock is None:
                reference_clock = mode
            require(type(mode) is bool and reference_clock is mode, 'Mixed cache clock sources')
            for key, value in data['input_sha256'].items():
                require(inputs.setdefault(key, value) == value, f'Changed input {key}')
            for case in data['cases'].values():
                for run in case['runs']:
                    name = run['command'][0]
                    role = 'accounting' if data['same_binary'] or run['role'] == 'isolated' else 'release'
                    require(name in data['input_sha256'] and executables.setdefault(role, name) == name,
                            f'Changed {role} runtime')
        require(set(release['input_sha256']) == set(paired['input_sha256']) | {executables['release']},
                'Different controls or assets')
        for key in release['requested']:
            require(key not in cases, f'Duplicate route {key}')
            try:
                cases[key] = compare_case(release['cases'][key], paired['cases'][key],
                                          reference_cache_clock=reference_clock)
            except (KeyError, TypeError, ValueError) as error:
                raise ValueError(f'{key} failed comparison ({error})') from error
    require(len(cases) == expected > 0, f'Received {len(cases)} routes, expected {expected}')
    runtimes = {name: inputs[path] for name, path in executables.items()}
    require(len(set(runtimes.values())) == 2, 'Missing independent release')
    totals = {field: number_totals(row[field] for row in cases.values())
              for field in ('storage', 'returns', 'cadence', 'calls')}
    totals['storage']['caller_counts'] = number_totals(row['storage']['caller_counts'] for row in cases.values())
    totals['dispatch'] = {k: number_totals(row['dispatch'][k] for row in cases.values())
                          for k in ('serial', 'direct')}
    if reference_clock:
        totals['cache_clock'] = number_totals(row['cache_clock'] for row in cases.values())
    linked = sum(bool(row['links']) for row in cases.values())
    require(linked in (0, expected), 'Mixed dispatcher identities across routes')
    require(not require_links or linked == expected, 'Missing dispatcher identities')
    if linked:
        totals['links'] = {k: number_totals(row['links'][k] for row in cases.values())
                           for k in ('serial', 'direct')}
    measured = sum(bool(row['registers']) for row in cases.values())
    require(measured in (0, expected), 'Mixed register coverage across routes')
    require(not require_registers or measured == expected, 'Missing register evidence')
    byte_cases = sum(row['register_bytes'] for row in cases.values())
    require(byte_cases in (0, expected), 'Mixed register byte coverage across routes')
    require(not require_bytes or byte_cases == expected, 'Missing register byte evidence')
    if byte_cases:
        totals['register_byte_routes'] = byte_cases
    lane_cases = sum(row['register_lanes'] for row in cases.values())
    require(lane_cases in (0, expected), 'Mixed register lane coverage across routes')
    require(not require_lanes or lane_cases == expected, 'Missing register lane evidence')
    if lane_cases:
        totals['register_lane_routes'] = lane_cases
    if measured:
        totals['registers'] = {k: number_totals(row['registers'][k] for row in cases.values())
                               for k in ('serial', 'direct')}
    return dict(passed=True, reports=sources, runtimes=runtimes, routes=len(cases),
                reference_cache_clock=reference_clock,
                audit_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                scope='Paired gameplay and output replay. Storage and return counts span each process. '
                      'Dispatch counts are limited to the joined gameplay interval. The serial control '
                      'restores the checked routes and may have fewer named phases. Native services can '
                      'run different numbers of times between captures. No throughput measurement.',
                totals=totals, cases=cases, retained_large_artifacts=[])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pair', nargs=2, type=Path, action='append', required=True,
                        metavar=('RELEASE_VS_ACCOUNTING', 'SAME_ACCOUNTING'))
    parser.add_argument('--expect-routes', type=int, required=True)
    parser.add_argument('--require-registers', action='store_true')
    parser.add_argument('--require-bytes', action='store_true')
    parser.add_argument('--require-lanes', action='store_true')
    parser.add_argument('--require-links', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    report = audit(args.pair, args.expect_routes, require_registers=args.require_registers,
                   require_links=args.require_links, require_bytes=args.require_bytes, require_lanes=args.require_lanes)
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['totals'], sort_keys=True))


if __name__ == '__main__':
    main()
