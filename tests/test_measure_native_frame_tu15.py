#!/usr/bin/env python3
"""Check gate201 controls, timing windows and comparator ordering without a GPU."""
import contextlib
import csv
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import measure_native_frame_tu15 as bench


class FrameControls(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH'))
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.runtime = self.root / 'runtime'
        self.reference = self.root / 'reference'
        self.report = self.root / 'report.json'
        self.runtime.touch()
        self.reference.touch()
        self.map = self.root / 'zanzibar.map'
        self.map.write_bytes(b'controls test')
        self.launches = []

    def launch(self, cmd, *, cwd, env, timeout, stdout, stderr):
        self.assertEqual(Path(cwd), self.root)
        samples = int(env.get('HALO2_REFERENCE_RENDER_SAMPLES', 0))
        if samples:
            self.assertEqual(env['HALO2_LOCAL_PUBLICATION_STATS'], '1')
            self.assertIn('--mp-reference-tick-cadence', cmd)
            stdout.write(self.fixed_display_log(samples) + '\n')
        else:
            self.assertNotIn('HALO2_LOCAL_PUBLICATION_STATS', env)
        self.assertNotIn('HALO2_CENSUS_NATIVE_BRIDGES', env)
        switches = {key: value for key, value in env.items() if key.startswith('HALO2_REFERENCE_INLINE_')
                    or key == 'HALO2_REFERENCE_MATERIAL_BANK_WRITES'}
        self.launches.append((Path(cmd[0]), switches, '--hidden' in cmd))
        stdout.write(bench.GPU_MARKER + '\nRender overlap: enabled\n' + bench.EXECUTOR_MARKER + '\n')
        image = Path(cmd[cmd.index('--screenshot') + 1])
        image.write_bytes(b'test frame')
        for gpu in (False, True):
            fields = [k for k in bench.METRICS if k.startswith('gpu_') == gpu]
            path = env['HALO2_RENDER_GPU_TIMINGS' if gpu else 'HALO2_RENDER_TIMINGS']
            with Path(path).open('w') as stream:
                keys = ['frame', 'render_width', 'render_height']
                keys += ['views'] if gpu else ['host_frame', 'host_views', 'host_timings_present',
                                              'host_tick_begin', 'host_tick_end']
                writer = csv.DictWriter(stream, delimiter='\t', fieldnames=keys + fields)
                writer.writeheader()
                previous = 1 if samples else 0
                ticks = ([2 + i // samples for i in range(378 * samples + 1)] if samples
                         else [*range(1, 61), *range(60, 381)])
                for i, tick in enumerate(ticks):
                    row = dict(frame=i, render_width=1920, render_height=1080)
                    row.update(dict.fromkeys(fields, .1))
                    if gpu:
                        row.update(views=1)
                    else:
                        row.update(host_frame=i+11, host_tick_begin=previous, host_tick_end=tick, host_match_step_calls=tick-previous,
                                   interval_ms=10 if tick != previous else 5, host_views=1, host_timings_present=1,
                                   host_view0_main_draws_ms=.7 if tick == previous else 1.8,
                                   view_material_slots=11, owner_constant_requested_bytes=2048,
                                   owner_constant_upload_bytes=720 if 'HALO2_REFERENCE_MATERIAL_BANK_WRITES' in env else 80,
                                   view_material_upload_bytes=240 if tick == previous else 880,
                                   unit_skin_reuses=5 if tick == previous else 2)
                    writer.writerow(row)
                    previous = tick
        if 'HALO2_LOCAL_FRAME_TIMINGS' in env:
            self.assertEqual(Path(cmd[0]), self.runtime)
            previous = 1 if samples else 0
            with Path(env['HALO2_LOCAL_FRAME_TIMINGS']).open('w') as stream:
                writer = csv.DictWriter(stream, delimiter='\t', fieldnames=bench.latency.FIELDS)
                writer.writeheader()
                for i, tick in enumerate(ticks):
                    after = ticks[i + 1] - tick if i + 1 < len(ticks) else 0
                    row = self.timing(i, previous, tick, after, pre=tick-previous if not i else 0)
                    if env.get('HALO2_REFERENCE_SERIAL_POOL'):
                        row['worker_jobs'] = 0
                    writer.writerow(row)
                    previous = tick
        return subprocess.CompletedProcess(cmd, 0)

    @staticmethod
    def timing(i, begin, end, post, pre=0):
        row = dict.fromkeys(bench.latency.FIELDS, 0)
        row.update(host_frame=i+11, host_tick_begin=begin, host_tick_end=end, pre_display_steps=pre,
                   pre_display_step_ns=pre*500_000, post_ready_steps=post, post_ready_step_ns=post*800_000,
                   post_ready_exposed_ns=post*200_000, prepare_overlap_ns=post*100_000,
                   draw_overlap_ns=post*300_000, sample_jobs=1, sample_compute_ns=9, sample_overlap_ns=8,
                   camera_jobs=2, worker_jobs=1, camera_batch_ns=30, camera_wait_ns=4, camera_compute_ns=40)
        for key, stamp in dict(display_begin=0, released=15, submit=30, draw_end=50, display_end=60, joined=90,
                               command_begin=18, audio_end=19, feedback_end=21, command_ready=22,
                               command_end=80 if post else 55).items():
            row[key + '_ns'] = (i * 100 + stamp) * 100_000
        return row

    def measure(self, *args):
        argv = [bench.__file__, '--runtime', str(self.runtime), '--maps', str(self.root),
                '--report-output', str(self.report), *args]
        # Even when a parent process is instrumented the candidate must remain clean.
        env = dict(HALO2_TEST_SCRATCH=str(self.root), DISPLAY=':0', HALO2_LOCAL_PUBLICATION_STATS='1',
                   HALO2_REFERENCE_INLINE_CAMERA_JOBS='1', HALO2_CENSUS_NATIVE_BRIDGES='1',
                   HALO2_LOCAL_FRAME_TIMINGS='unrequested.tsv')
        with (patch.dict(os.environ, env), patch.object(sys, 'argv', argv),
              patch.dict(bench.MAP_HASHES, zanzibar=bench.parity.file_sha256(self.map)),
              patch.object(bench.parity, 'validate_image', return_value=None),
              patch.object(bench.subprocess, 'run', side_effect=self.launch),
              contextlib.redirect_stdout(io.StringIO())):
            bench.main()
        return json.loads(self.report.read_text())

    def test_joined_open_cadence(self):
        result = self.measure('--visible', '--frame-latency', '--serial-workers', '--runs', '2',
                              '--reference-runtime', str(self.reference))
        self.assertTrue(result['passed'])
        summary = result['frame_latency']
        self.assertEqual(set(summary['pooled']), {'candidate', 'serial_workers'})
        candidate = summary['pooled']['candidate']
        self.assertEqual(candidate['frames'], 602)
        self.assertEqual(candidate['command_late'], 600)
        self.assertEqual(candidate['by_tick_count']['0']['frames'], 2)
        self.assertEqual(candidate['by_tick_count']['1']['stats']['exposed_advance_ms'][0], 2)
        self.assertEqual(candidate['counts']['worker_jobs'], 602)
        self.assertEqual(summary['pooled']['serial_workers']['counts']['worker_jobs'], 0)
        for run in result['runs']:
            self.assertNotIn('HALO2_LOCAL_PUBLICATION_STATS', run['env'])
            self.assertNotIn('--mp-reference-tick-cadence', run['command'])
            if run['role'] == 'reference':
                self.assertNotIn('local_latency', run)
                continue
            self.assertEqual(run['local_latency']['frames'], run['frames'])
            for sample in run['slow_frames']:
                data = sample['local_latency']
                self.assertEqual(data['previous_host_frame'], sample['frame'] + 10)
                self.assertEqual(data['host_frame'], sample['frame'] + 11)
                self.assertEqual(data['submit_interval_ms'], 10)
                self.assertAlmostEqual(sum(data[k] for k in summary['interval_parts']), 10)
                self.assertEqual(sum(data[k] for k in summary['command_overrun_parts']), 2)
                self.assertEqual(data['post_ready_steps'], sample['current']['steps'])
                self.assertEqual(data['feedback_ms'], .2)
                self.assertEqual(data['exposed_feedback_ms'], 0)
                self.assertEqual(data['post_ready_exposed_ms'], .2)

    def test_joined_fixed(self):
        fixed = self.measure('--fixed-samples', '2', '--frame-latency')
        self.assertEqual(fixed['frame_latency']['pooled']['candidate']['frames'], 600)
        self.assertEqual(fixed['frame_latency']['pooled']['candidate']['command_late'], 300)
        self.assertIn('handoffs', fixed)

    def test_latency_default_off(self):
        default = self.measure()
        self.assertNotIn('frame_latency', default)
        self.assertNotIn('HALO2_LOCAL_FRAME_TIMINGS', default['runs'][0]['env'])

    def test_late_feedback_and_catchup(self):
        prev = self.timing(0, 8, 8, 1)
        row = self.timing(1, 8, 10, 0, pre=1)
        # The command wakes after display retirement. Only its uncovered
        # audio, feedback and subsequent gameplay count as an overrun.
        prev.update(command_begin_ns=6_200_000, audio_end_ns=6_400_000, feedback_end_ns=6_800_000,
                    command_ready_ns=7_000_000, prepare_overlap_ns=0, draw_overlap_ns=0,
                    post_ready_exposed_ns=800_000)
        joined = self.join_latency([prev, row])[0]['latency']
        self.assertEqual(joined['exposed_wake_ms'], .2)
        self.assertEqual(joined['exposed_feedback_ms'], .4)
        self.assertEqual(joined['exposed_advance_ms'], 1)
        self.assertEqual(joined['pre_display_step_ms'], .5)
        self.assertEqual(joined['post_ready_step_ms'], .8)
        self.assertEqual(joined['renderer_minus_submit_ms'], -1)

    def join_latency(self, rows, role='candidate', columns=None):
        path = self.root / 'joined.tsv'
        with path.open('w') as out:
            writer = csv.DictWriter(out, delimiter='\t', fieldnames=columns or bench.latency.FIELDS)
            writer.writeheader()
            writer.writerows(rows)
        host = [dict(frame=i, host_frame=i+11, host_tick_begin=8, host_tick_end=8+2*i, host_match_step_calls=2*i)
                for i in range(2)]
        return bench.latency.join(path, host, [dict(frame=1, interval_ms=9, steps=2)], role)

    def test_rejects_unpaired_latency(self):
        prev = self.timing(0, 8, 8, 1)
        row = self.timing(1, 8, 10, 0, pre=1)
        self.join_latency([prev, row])
        for change in [dict(host_frame=0), dict(host_tick_end=9), dict(pre_display_steps=0),
                       dict(pre_display_step_ns=1_000_001), dict(camera_wait_ns=31), dict(worker_jobs=3),
                       dict(display_end_ns=0), dict(joined_ns=0), dict(feedback_end_ns=0),
                       dict(command_begin_ns='-1'), dict(sample_compute_ns='bad')]:
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.join_latency([prev, {**row, **change}])
        for change in [dict(post_ready_steps=0), dict(post_ready_exposed_ns=800_001), dict(draw_overlap_ns=600_000)]:
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.join_latency([{**prev, **change}, row])
        for rows in [[prev], [prev, row, row], [row, prev]]:
            with self.assertRaises(ValueError):
                self.join_latency(rows)
        with self.assertRaises(ValueError):
            self.join_latency([prev, row], 'serial_workers')
        with self.assertRaises(ValueError):
            self.join_latency([prev, row], columns=bench.latency.FIELDS + ['duplicate'])

    def test_selective_switches(self):
        args = [arg for stage in bench.STAGES for arg in ('--inline-only', stage)]
        result = self.measure('--reference-runtime', str(self.reference), '--inline-workers', *args)
        self.assertTrue(result['passed'])
        self.assertEqual(set(bench.STAGES),
                         {'world_jobs', 'camera_jobs', 'sample', 'scene_packets', 'scene_cameras', 'shadow_jobs',
                          'unit_skins', 'light_jobs', 'depth_materials', 'hud_images'})
        expected = {'inline': dict(bench.INLINE)}
        expected.update({'inline_' + stage: {'HALO2_REFERENCE_INLINE_' + stage.upper(): '1'}
                         for stage in bench.STAGES})
        self.assertEqual(result['inline_controls'], expected)
        self.assertEqual(self.launches, [(self.reference, {}, True),
                         *((self.runtime, switches, True) for switches in expected.values()),
                         (self.runtime, {}, True)])
        self.assertEqual(result['complete_pairs']['attempts'], [1])
        for run in result['runs']:
            self.assertEqual(run['ticks_advanced'], 300)
            self.assertEqual(run['by_tick_count']['0']['count'], 1)
            self.assertEqual(run['by_tick_count']['1']['count'], 300)
            for steps, draws, hits in [('0', .7, 5), ('1', 1.8, 2)]:
                by_step = run['by_tick_count'][steps]
                self.assertAlmostEqual(by_step['host_view0_main_draws_ms'][0], draws)
                self.assertEqual(by_step['unit_skin_reuses'][0], hits)
            self.assertAlmostEqual(run['fps'], 301 * 1000 / 3005)

    def test_reversed_pairs_and_hidden_warmup(self):
        report = self.measure('--runs', '2', '--visible', '--warmup', '--inline-only', 'shadow_jobs')
        self.assertEqual([r['role'] for r in report['runs']],
                         ['inline_shadow_jobs', 'candidate', 'candidate', 'inline_shadow_jobs'])
        self.assertEqual([hidden for _, _, hidden in self.launches], [True, True, False, False, False, False])
        self.assertEqual(report['complete_pairs']['attempts'], [1, 2])
        self.assertEqual(set(report['pooled']), {'inline_shadow_jobs', 'candidate'})

    def test_whole_bank_comparison_keeps_workers_and_records_uploads(self):
        report = self.measure('--whole-banks', '--runs', '2')
        baseline = {'HALO2_REFERENCE_MATERIAL_BANK_WRITES': '1'}
        self.assertEqual(self.launches, [(self.runtime, switches, True) for switches in (baseline, {}, {}, baseline)])
        for name, sent in (('whole_banks', 720), ('candidate', 80)):
            stats = report['pooled'][name]['stats']
            self.assertEqual(stats['view_material_slots'][0], 11)
            self.assertEqual(stats['owner_constant_requested_bytes'][0], 2048)
            self.assertEqual(stats['owner_constant_upload_bytes'][0], sent)
            groups = report['pooled'][name]['by_tick_count']
            self.assertEqual(groups['0']['view_material_upload_bytes'][0], 240)
            self.assertEqual(groups['1']['view_material_upload_bytes'][0], 880)

    def test_scene_camera_comparator_keeps_workers_enabled(self):
        self.measure('--inline-only', 'scene_cameras')
        self.assertEqual(self.launches, [
            (self.runtime, {'HALO2_REFERENCE_INLINE_SCENE_CAMERAS': '1'}, True),
            (self.runtime, {}, True)])

    def test_slow_frames_keep_adjacent_serials_and_double_steps(self):
        rows = [dict(frame=41 + i, tick=tick, steps=steps, interval_ms=elapsed)
                for i, (tick, steps, elapsed) in enumerate([
                    (60, 1, 40), (60, 0, 4), (62, 2, 24), (63, 1, 51)])]
        spans = bench.slow_frames(rows, 2)
        self.assertEqual([v['frame'] for v in spans], [44, 41, 43])
        self.assertIsNone(spans[0]['following'])
        self.assertIsNone(spans[1]['previous'])
        self.assertEqual((spans[2]['tick_begin'], spans[2]['tick_end']), (60, 62))
        self.assertEqual([spans[2][k]['frame'] for k in ('previous', 'current', 'following')], [42, 43, 44])
        self.assertEqual(len(bench.slow_frames(rows, 1)), 2)
        self.assertEqual(bench.slow_frames([]), [])

    def test_fixed_command_handoff(self):
        for samples, frames, stepped in [(1, 379, 378), (2, 757, 379)]:
            log = (f'Local preparation frames={frames} steps=379 independent_packets={frames - 1} '
                   f'prepare_ns={frames * 9000000} independent_ns={frames * 5000000} overlap_ns=379000000')
            reference = bench.handoff(log, samples, 'reference')
            self.assertEqual(reference['timing_basis'], 'aggregate_only')
            self.assertEqual(reference['release_ms'], 4)
            self.assertEqual(reference['overlap_ms_per_step'], 1)
            self.assertNotIn('stepped_ready_ms', reference)
            with self.assertRaises(ValueError):
                bench.handoff(log, samples, 'candidate')
            for group, count in [('stepped', stepped), ('repeated', frames - stepped)]:
                log += (f' {group}_frames={count} {group}_release_ns={count * 4000000}'
                        f' {group}_ready_ns={count * 5500000} {group}_prepare_ns={count * 9000000}')
            candidate = bench.handoff(log, samples, 'candidate')
            self.assertEqual(candidate['timing_basis'], 'legacy_loop_steps')
            self.assertEqual(candidate['stepped_release_ms'], 4)
            self.assertEqual(candidate['repeated_ready_ms'], 5.5)
            self.assertEqual(bench.handoff(log + ' worker_jobs=0', samples, 'serial_workers')['prepare_ms'], 9)
            for bad in [log + ' worker_jobs=1', log + '\n' + log,
                        log.replace('steps=379', 'steps=378'), log.replace('stepped_ready_ns=', 'missing=')]:
                with self.assertRaises((ValueError, KeyError)):
                    bench.handoff(bad, samples, 'serial_workers')

    @staticmethod
    def fixed_display_log(samples):
        frames = 378 * samples + 1
        release = 379 * 4000000 + (frames - 379) * 2000000
        log = (f'Local preparation frames={frames} steps=379 independent_packets={frames - 1} '
               f'prepare_ns={frames * 9000000} independent_ns={frames * 9000000 - release} '
               f'overlap_ns=379000000 ready_ns={release + frames * 100000} worker_jobs=0 '
               'handoff_version=2 post_ready_steps=378')
        # A repeated display releases earlier, so grouping by whether the next
        # command advances reverses the apparent cost at two displays per tick.
        for name, n, ns in (('stepped', 379, 4000000), ('repeated', frames - 379, 2000000),
                            ('command_stepped', 378, 4000000 // samples), ('command_idle', frames - 378, 4000000)):
            log += (f' {name}_frames={n} {name}_release_ns={n * ns}'
                    f' {name}_ready_ns={n * (ns + 100000)} {name}_prepare_ns={n * 9000000}')
        return log

    def test_single_display_handoffs(self):
        self.check_fixed_timings(1)

    def test_repeated_display_handoffs(self):
        self.check_fixed_timings(2)

    def check_fixed_timings(self, samples):
        result = self.measure('--fixed-samples', str(samples), '--serial-workers', '--runs', '2')
        handoffs = result['handoffs']
        self.assertEqual(set(handoffs['timing_basis'].values()), {'display_ticks_and_post_ready_steps'})
        means = handoffs['means']['candidate']
        self.assertEqual(means['display_stepped_release_ms'], 4)
        self.assertNotIn('stepped_release_ms', means)
        self.assertEqual(means['command_stepped_release_ms'], 4 / samples)
        self.assertEqual(means['command_idle_ready_ms'], 4.1)
        if samples == 2:
            self.assertEqual(means['display_repeated_ready_ms'], 2.1)
        else:
            self.assertNotIn('display_repeated_ready_ms', means)
        self.assertEqual(handoffs['comparisons']['serial_workers']['command_stepped_ready_ms']['paired_savings'],
                         [0, 0])

    def test_display_handoffs_reject_inconsistent_counters_and_cadence(self):
        log = self.fixed_display_log(1)
        for bad in (log.replace('handoff_version=2 ', ''), log.replace('handoff_version=2', 'handoff_version=3'),
                    log + ' handoff_version=2', log.replace('post_ready_steps=378', 'post_ready_steps=377'),
                    log.replace('command_idle_frames=1', 'command_idle_frames=0'),
                    log.replace(' stepped_frames=379', ' stepped_frames=378'),
                    log.replace('command_idle_ready_ns=', 'omitted='),
                    log.replace('command_idle_ready_ns=4100000', 'command_idle_ready_ns=4000000'),
                    log.replace('command_idle_ready_ns=4100000', 'command_idle_ready_ns=3900000'),
                    log.replace('repeated_prepare_ns=0', 'repeated_prepare_ns=1'),
                    log.replace('post_ready_steps=378', 'post_ready_steps=378.1')):
            with self.subTest(log=bad), self.assertRaises(ValueError):
                bench.handoff(bad, 1, 'candidate')
        handoff = bench.handoff(self.fixed_display_log(2), 2, 'candidate')
        steps = [1, 0] * 378 + [1]
        for sequence in (steps[:-1], [0, 1] + steps[2:], [1, 1, 0] + steps[3:], [2, 0, 0] + steps[3:]):
            rows = [dict(host_tick_begin=1, host_tick_end=1 + step) for step in sequence]
            with self.assertRaises(ValueError):
                bench.check_display_handoffs(handoff, rows, 2)

    def test_mixed_versions_compare_aggregates_only(self):
        modern = bench.handoff(self.fixed_display_log(2), 2, 'candidate')
        legacy = bench.handoff(self.fixed_display_log(2).split(' command_stepped_frames=')[0].replace(
            'handoff_version=2 post_ready_steps=378 ', ''), 2, 'reference')
        legacy.pop('timing_basis')  # A previously saved report.
        roles = ['reference', 'candidate']
        runs = [dict(attempt=1, role=role, handoff=data, complete_window=True, image_sha256='image')
                for role, data in zip(roles, [legacy, modern])]
        compared = bench.compare_handoffs(runs, roles, 1)
        self.assertEqual(compared['timing_basis']['reference'], 'legacy_loop_steps')
        self.assertEqual(set(compared['comparisons']['reference']), {'prepare_ms', 'release_ms', 'overlap_ms_per_step'})
        with self.assertRaises(ValueError):
            bench.compare_handoffs(runs + [dict(r, attempt=2, handoff=modern) for r in runs], roles, 2)
        legacy['timing_basis'] = modern['timing_basis']
        with self.assertRaises(ValueError):
            bench.compare_handoffs(runs, roles, 1)

    def test_handoff_comparison(self):
        def run(i, role, release, ready=None):
            values = dict(release_ms=release, counters={})
            if ready is not None:
                values['counters']['stepped_frames'] = 378
                values['stepped_ready_ms'] = ready
            return dict(attempt=i, role=role, handoff=values, complete_window=True, image_sha256='image')
        first = [run(1, 'reference', 8), run(1, 'inline', 7, 9), run(1, 'candidate', 5, 6)]
        second = [run(2, 'candidate', 6, 7), run(2, 'inline', 5, 6), run(2, 'reference', 7)]
        roles = ['reference', 'inline', 'candidate']
        result = bench.compare_handoffs(first + second, roles, 2)
        self.assertEqual(result['means']['candidate']['release_ms'], 5.5)
        self.assertEqual(result['comparisons']['reference']['release_ms']['paired_savings'], [3, 1])
        self.assertNotIn('stepped_ready_ms', result['comparisons']['reference'])
        self.assertEqual(result['comparisons']['inline']['stepped_ready_ms']['mean_savings'], 1)
        for bad in ([], second[1:], second + second[:1],
                    [dict(second[0], image_sha256='other'), *second[1:]],
                    [dict(second[0], complete_window=False), *second[1:]]):
            with self.assertRaises(ValueError):
                bench.compare_handoffs(first + bad, roles, 2)

    def test_vehicle_route_uses_its_own_map_for_every_role(self):
        route = self.root / 'dune.map'
        route.write_bytes(b'archive for moving vehicles')
        digest = bench.parity.file_sha256(route)
        with patch.dict(bench.MAP_HASHES, dune=digest):
            result = self.measure('--reference-runtime', str(self.reference), '--map-name', 'dune', '--warmup')
            self.assertEqual(result['map_name'], 'dune')
            self.assertEqual(result['map_sha256'], digest)
            for run in result['warmup'] + result['runs']:
                cmd = run['command']
                self.assertEqual(cmd[cmd.index('--map') + 1], '@HALO2_TEST_SCRATCH@/dune.map')
            route.write_bytes(b'unrelated map')
            with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
                self.measure('--map-name', 'dune')

    def test_worker_pool_switch_is_independent_of_inline_controls(self):
        report = self.measure('--serial-workers')
        self.assertEqual([r['role'] for r in report['runs']], ['serial_workers', 'candidate'])
        self.assertEqual(report['inline_controls']['serial_workers'], {'HALO2_REFERENCE_SERIAL_POOL': '1'})

    def test_default_is_clean(self):
        result = self.measure()
        self.assertEqual(self.launches, [(self.runtime, {}, True)])
        self.assertEqual(result['inline_controls'], {})
        with self.assertRaises(ValueError):
            bench.inline_controls('inline_other')


if __name__ == '__main__':
    unittest.main()
