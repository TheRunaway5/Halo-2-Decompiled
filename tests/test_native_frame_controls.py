#!/usr/bin/env python3
"""Replayed native frame evidence must cover both controls and every route."""
from copy import deepcopy
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from audit_native_frame_controls import audit, compare_case
from native_execution_report import LANE_FIELDS, summarize_dispatch_links
from native_execution_report import OPERAND_FIELDS, OPERAND_KINDS, SCALAR_FIELDS, REGISTER_FIELDS, register_counts, register_report


def loop(serial):
    return dict(passed=True, translated_statements=12 if serial else 0, translated_owners=[],
                active_phases=['command', 'display'] if serial else
                ['move', 'update', 'effects', 'late', 'command', 'display', 'placement'],
                required_calls=dict(fields=['site', 'target', 'tail', 'entries'], entries=1,
                                    rows=[[0x1100, 0x1200, 0, 1]]),
                stack_accesses=dict(fields=SCALAR_FIELDS,
                                    rows=[[0x1100, 0x1200, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0]]),
                stack_operands=dict(fields=OPERAND_FIELDS, kinds=list(OPERAND_KINDS),
                                    rows=[[0x1100, 0x1200, 0, 0x1204, 0, 4, 0, 1]]),
                unmarked=dict(entries=0), totals=dict(literal_statements=3),
                native_service_observations=dict(entries=1, literal_statements=3))


def fixture(paired):
    digest = '1' * 64
    base = dict(states=1, state_sha256=digest, gpu='fixture', image_sha256=digest,
                endpoint=dict(tick=2), script_sha256=digest, banks=dict(sha256=digest),
                audio_sha256=None, mixes=0, checks=dict(complete=True), exit_code=0)
    checked = dict(base, role='serial', command=['account' if paired else 'release'],
                   eager_node_storage=dict(matrices=1, bounds=1, rebuilds=1, consumers=1,
                                           initialized=65536, unchanged=0), consumer_node_storage={})
    direct = dict(base, role='isolated', command=['account'], execution=dict(passed=True, frame_loop=loop(False)),
                  pipeline=dict(frames=1), render_fields=dict(journal_frames=0, undo_bytes=0, undo_writes=0),
                  node_storage=dict(matrices=1, bounds=1, full=32768, initialized=512),
                  consumer_node_storage=dict(deferred=0, updates=1, rebuilds=0, states=0, products=0,
                                             full=16384, initialized=256),
                  rebuild_storage=dict(calls=1, full=16384, initialized=256), eager_node_storage={})
    matches = dict.fromkeys(('script', 'device', 'gameplay', 'endpoint', 'commands', 'image', 'audio'), True)
    inputs = {'account': 'f' * 64, 'map': 'e' * 64}
    if paired:
        checked.update(serial_execution=loop(True), pair_returns=dict(calls=5, direct=0, bytes_per_call=29,
                                                                     sha256='c' * 64))
        direct.update(pair_simplex=dict(calls=3, policy=1, inputs=1),
                      pair_returns=dict(calls=5, direct=3, bytes_per_call=29, sha256='b' * 64))
        matches.update(observed_control=True, observed_eager_storage=True, reference_cull_work=True,
                       reference_shadow_fp=True, pair_caller_count=True, pair_caller_bytes=True)
    else:
        inputs['release'] = 'd' * 64
    return dict(passed=True, same_binary=paired, inputs_unchanged=True, require_independent=True,
                require_native_execution=True, require_native_frame=True, on_demand_poses=True,
                input_sha256=inputs, requested=['movement'],
                cases=dict(movement=dict(passed=True, case=dict(tick=2), matches=matches, runs=[checked, direct])))


class Controls(unittest.TestCase):
    def setUp(self):
        self.release = fixture(False)
        self.pair = fixture(True)

    def check(self, expected=1, **options):
        with tempfile.TemporaryDirectory() as scratch:
            paths = [Path(scratch) / name for name in ('r.json', 'p.json')]
            for path, data in zip(paths, [self.release, self.pair], strict=True):
                path.write_text(json.dumps(data))
            return audit([paths], expected, **options)['totals']

    def test_matching_roles_and_distinct_services(self):
        service = self.pair['cases']['movement']['runs'][1]['execution']['frame_loop']
        service['native_service_observations'].update(entries=3, literal_statements=9)
        service['totals']['literal_statements'] = 9
        result = self.check()
        self.assertEqual(result['returns'], dict(pairs=5, direct_pairs=3, checked_pairs=2, caller_bytes=145))
        self.assertEqual(result['storage']['initialized'], 1024)
        self.assertEqual(result['dispatch']['direct']['measured'], 1)
        self.assertEqual(result['calls']['service_direct_run'], 3)

    def test_replay_clock_samples(self):
        for report in (self.release, self.pair):
            report['reference_cache_clock'] = True
            for run in report['cases']['movement']['runs']:
                run['environment'] = dict(HALO2_REFERENCE_FRAME_CACHE_CLOCK='1')
                run['checks']['cache_clock'] = True
                run['endpoint']['tick'] = 7
                run['cache_clock'] = dict(steps=7, reads=9)
        self.assertEqual(self.check()['cache_clock'], dict(steps=7, reads=9))
        # Even matching samples cannot cover a longer gameplay replay.
        for report in (self.release, self.pair):
            for run in report['cases']['movement']['runs']:
                run['endpoint']['tick'] = 8
        with self.assertRaisesRegex(ValueError, 'Incomplete cache clock samples'):
            self.check()
        for report in (self.release, self.pair):
            for run in report['cases']['movement']['runs']:
                run['endpoint']['tick'] = 7
        on = self.pair['cases']['movement']['runs'][1]
        for change in (dict(steps=True, reads=1), dict(steps=7, reads=15),
                       dict(steps=7, reads=6), dict(steps=7, reads=8), {}):
            on['cache_clock'] = change
            with self.assertRaises(ValueError):
                self.check()
        on['cache_clock'] = dict(steps=7, reads=9)
        on['environment'].clear()
        with self.assertRaises(ValueError):
            self.check()
        on['environment']['HALO2_REFERENCE_FRAME_CACHE_CLOCK'] = '1'
        self.release['reference_cache_clock'] = False
        with self.assertRaises(ValueError):
            self.check()
        self.pair['reference_cache_clock'] = False
        with self.assertRaises(ValueError):
            self.check()

    def test_dispatcher_identities_on_replay(self):
        def sample(caller):
            owner = (('test.cpp', 'a', 'b', 'tu15'), caller, 'tu15', 0, 0)
            return summarize_dispatch_links({(0x1100, 0x1200, 0, 0, owner): 1,
                                             (0x1100, 0x1200, 0, 1, owner): 2})

        with self.assertRaisesRegex(ValueError, 'Missing dispatcher identities'):
            self.check(require_links=True)
        release = self.release['cases']['movement']['runs'][1]['execution']['frame_loop']
        serial, actual = self.pair['cases']['movement']['runs']
        direct = actual['execution']['frame_loop']
        release['dispatch_links'] = sample('caller')
        with self.assertRaisesRegex(ValueError, 'Mixed dispatcher identity'):
            self.check()
        serial['serial_execution']['dispatch_links'] = sample('checked')
        direct['dispatch_links'] = sample('caller')
        self.assertEqual(self.check(require_links=True)['links']['direct'], dict(arrivals=1, children=2))
        direct['dispatch_links'] = sample('changed')
        with self.assertRaisesRegex(ValueError, 'Changed dispatcher identities'):
            self.check()
        for name, value in (('arrivals', 0), ('children', 1), ('units', []), ('owners', []),
                            ('fields', []), ('rows', [])):
            direct['dispatch_links'] = dict(sample('caller'), **{name: value})
            with self.subTest(field=name), self.assertRaises(ValueError):
                self.check()

    def test_register_coverage_and_replayed_changes(self):
        def changes(changed, hi=0):
            calls = {(0x1100, 0x1200, 0): 1}
            values = dict(site=0x1100, target=0x1200, measured=1, same_except_esp=1-changed,
                          gp_except_esp=changed, eax=changed, esp=1, xmm=hi, xmm1_hi=hi)
            raw = dict(register_fields=REGISTER_FIELDS,
                       register_rows=[[values.get(k, 0) for k in REGISTER_FIELDS]])
            return register_report(register_counts(raw, calls), calls)['register_changes']

        with self.assertRaisesRegex(ValueError, 'Missing register evidence'):
            self.check(require_registers=True)
        release = self.release['cases']['movement']['runs'][1]['execution']['frame_loop']
        serial, actual = self.pair['cases']['movement']['runs']
        direct = actual['execution']['frame_loop']
        release['register_changes'] = changes(1)
        direct['register_changes'] = changes(1)
        with self.assertRaisesRegex(ValueError, 'Mixed register coverage'):
            self.check()
        serial['serial_execution']['register_changes'] = changes(0)
        result = self.check(require_registers=True)['registers']
        self.assertEqual(result['direct']['eax'], 1)
        self.assertEqual(result['serial']['eax'], 0)
        with self.assertRaisesRegex(ValueError, 'Missing register byte evidence'):
            self.check(require_bytes=True)
        mask = dict(byte_fields=['site', 'target', 'tail', 'mask', 'unwound', 'entries'],
                    byte_rows=[[0x1100, 0x1200, 0, 0x10001, 0, 1]])
        release['register_changes'].update(mask)
        with self.assertRaisesRegex(ValueError, 'Mixed register byte coverage'):
            self.check()
        direct['register_changes'].update(mask)
        serial['serial_execution']['register_changes'].update(
            dict(mask, byte_rows=[[0x1100, 0x1200, 0, 0x10000, 0, 1]]))
        self.check(require_bytes=True)
        with self.assertRaisesRegex(ValueError, 'Missing register lane evidence'):
            self.check(require_lanes=True)
        for frame in (release, direct):
            frame['register_changes'] = dict(changes(1, hi=1), **mask, lane_fields=LANE_FIELDS,
                                             lane_rows=[[0x1100, 0x1200, 0, 0x10001, 32, 0, 0, 0, 0, 0, 1]])
        with self.assertRaisesRegex(ValueError, 'Mixed register lane coverage'):
            self.check()
        serial['serial_execution']['register_changes'].update(lane_fields=LANE_FIELDS, lane_rows=[])
        self.assertEqual(self.check(require_lanes=True)['register_lane_routes'], 1)
        # Both executions still changed one upper lane of XMM1, but a
        # different dword changed. Coarse counts and GP masks agree.
        direct['register_changes']['lane_rows'][0][4] = 64
        with self.assertRaisesRegex(ValueError, 'Changed register lane masks'):
            self.check()
        for frame in (release, direct):
            frame['register_changes'] = dict(changes(1), **mask)
        serial['serial_execution']['register_changes'] = dict(
            changes(0), **dict(mask, byte_rows=[[0x1100, 0x1200, 0, 0x10000, 0, 1]]))
        direct['register_changes']['byte_rows'] = [[0x1100, 0x1200, 0, 0x10002, 0, 1]]
        with self.assertRaisesRegex(ValueError, 'Changed register byte masks'):
            self.check()
        release['register_changes'] = changes(1)
        serial['serial_execution']['register_changes'] = changes(0)
        direct['register_changes'] = changes(0)
        with self.assertRaisesRegex(ValueError, 'Changed register counts'):
            self.check()
        direct['register_changes'] = changes(1)
        direct['register_changes']['totals']['eax'] = 0
        with self.assertRaisesRegex(ValueError, 'Register totals differ'):
            self.check()

    def test_missing_or_mixed_sources(self):
        with self.assertRaises(ValueError):
            self.check(expected=2)
        self.pair['input_sha256']['map'] = 'a' * 64
        with self.assertRaises(ValueError):
            self.check()
        self.pair = fixture(True)
        self.pair['cases']['movement']['runs'][0]['command'][0] = 'release'
        with self.assertRaises(ValueError):
            self.check()

    def changed(self, section, field, value, role=1):
        pair = deepcopy(self.pair['cases']['movement'])
        row = pair['runs'][role] if role is not None else pair
        for key in section:
            row = row[key]
        row[field] = value
        with self.assertRaises(ValueError):
            compare_case(self.release['cases']['movement'], pair)

    def test_consumer_counts_and_bytes(self):
        self.changed(['consumer_node_storage'], 'initialized', 128)
        self.changed(['consumer_node_storage'], 'full', 0)
        self.changed(['consumer_node_storage'], 'states', 1)
        self.changed(['node_storage'], 'initialized', 1024)
        self.changed(['eager_node_storage'], 'initialized', 16384, 0)
        self.changed(['render_fields'], 'undo_writes', 1)

    def test_outputs_and_returns(self):
        self.changed([], 'image_sha256', '0' * 64)
        self.changed([], 'state_sha256', '0' * 64, 0)
        self.changed(['banks'], 'sha256', '3' * 64, 0)
        self.changed(['matches'], 'pair_caller_bytes', False, None)
        self.changed(['pair_returns'], 'first_difference', 0)
        self.changed(['pair_returns'], 'direct', 4)
        self.changed(['pair_returns'], 'sha256', 'b' * 64, 0)
        self.changed(['pair_simplex'], 'faults', 1)
        self.changed(['pair_simplex'], 'policy', -1)

    def test_translated_or_incomplete_loops(self):
        frame = ['execution', 'frame_loop']
        self.changed(frame, 'active_phases', ['command', 'display'])
        self.changed(frame, 'translated_statements', 1)
        self.changed(frame + ['unmarked'], 'entries', 1)
        self.changed(frame + ['stack_operands', 'rows', 0], 3, 0x1206)
        self.changed(['serial_execution', 'stack_operands'], 'rows', [], 0)
        self.changed(['serial_execution', 'required_calls'], 'entries', 0, 0)


if __name__ == '__main__':
    unittest.main()
