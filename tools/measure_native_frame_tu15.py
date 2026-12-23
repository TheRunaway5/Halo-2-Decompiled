#!/usr/bin/env python3
"""Time the gate201 movement tape on the normal frame clock or at fixed cadence.

Use tools/run_test.py. The runner owns the TSVs, screenshot, caches and log.
Only the aggregate JSON and a short diagnostic summary leave the scratch tree.
"""
import argparse
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import re
import statistics
import subprocess
import time

import native_frame_latency as latency
from perf_4k60 import parity

SCRIPT = '37657553245666b3e0a2b7e2095951f214e6c9e91dad4cd2c3b66bd176755fa9'
MAP_HASHES = {
    'zanzibar': '2751a31d21e01ff516f4a4300602e101579a7df59364716e884f8f7c28bfa080',
    'dune': '5ea54b1f229f3bde277320c2308fc3bf85ed813aad8a4a653699a136e5d0db3b',
    'coagulation': '2bb23227c845c14d80360a67cff42588344adad9529af47e04d34703db623b19',
}
SIZE = (1920, 1080)
INLINE = dict(HALO2_REFERENCE_INLINE_CAMERA_JOBS='1', HALO2_REFERENCE_INLINE_SAMPLE='1',
              HALO2_REFERENCE_INLINE_SCENE_PACKETS='1', HALO2_REFERENCE_INLINE_SHADOW_JOBS='1',
              HALO2_REFERENCE_INLINE_UNIT_SKINS='1', HALO2_REFERENCE_INLINE_DEPTH_MATERIALS='1')
STAGES = ('sample', 'scene_packets', 'scene_cameras', 'unit_skins', 'shadow_jobs', 'light_jobs', 'hud_images',
          'world_jobs', 'camera_jobs', 'depth_materials')
GPU_MARKER = 'Multiplayer GPU: NVIDIA GeForce RTX 5080 split_views=1'
EXECUTOR_MARKER = 'Local presentation executor: independent'
METRICS = (
    'interval_ms', 'host_match_step_calls', 'host_match_step_ms', 'host_input_ms', 'host_common_ms',
    'host_pre_render_ms', 'host_shared_pre_view_ms', 'host_state_projection_ms', 'host_post_step_ms',
    'host_view0_camera_lighting_ms', 'host_view0_static_world_ms', 'host_view0_objects_ms',
    'host_view0_body_ms', 'host_view0_first_person_ms', 'host_view0_hud_ms',
    # Nested inside model collection. Keep these separate when comparing reused work.
    'host_view0_model_collection_ms', 'host_view0_main_cull_ms', 'host_view0_main_commands_ms',
    'host_view0_main_draws_ms', 'host_view0_shadow_selection_ms', 'host_view0_shadow_roots_ms',
    'skin_prepare_ms', 'unit_skin_builds', 'unit_skin_reuses', 'presentation_upload_bytes',
    'presentation_retained_bytes', 'commands_ms', 'acquire_ms',
    # Count per-view traffic separately from time inside geometry binding.
    'global_material_slots', 'view_material_slots', 'view_material_upload_bytes',
    'owner_constant_requested_bytes', 'owner_constant_upload_bytes',
    'draw_push_requested_bytes', 'draw_push_bytes', 'view_material_ms', 'owner_bind_ms',
    'path_shadow_bind_ms', 'host_texture_camera_prepare_ms',
    'fence_ms', 'global_ms', 'geometry_bind_ms', 'world_native_prepare_ms', 'world_storage_upload_ms',
    'world_native_shadow_generate_prepared_draws', 'world_native_shadow_apply_prepared_draws',
    'world_native_light_prepared_draws',
    'present_ms', 'renderer_ms', 'pack_ms', 'gpu_compute_ms', 'gpu_scene_ms', 'gpu_present_copy_ms',
    'gpu_total_ms',
)


# Same tape as perf_4k60/parity.py with motion=True, 380 ticks, 1 player, no trigger.
# Its capture() also fixes cadence and interpolation, so only reuse the input format.
def movement():
    rows = ['# tick player fire reload [grenade yaw pitch move x y jump]\n']
    for tick in range(380):
        grenade = int(tick % 45 == 20)
        jump = ' jump' if tick % 60 == 30 else ''
        rows.append(f'{tick} 0 0 0 {grenade} {0.015 * tick:.4f} 0 move 0.0 1.0{jump}\n')
    return ''.join(rows).encode('ascii')


def table(path):
    with path.open() as stream:
        rows = list(csv.DictReader(stream, delimiter='\t'))
    if not rows or any(None in row or None in row.values() for row in rows):
        raise ValueError(f'Empty or malformed {path.name}')
    if [int(r['frame']) for r in rows] != list(range(len(rows))):
        raise ValueError(f'Non-contiguous renderer serials in {path.name}')
    return rows


def window(host, gpu):
    """Join renderer serials first. GPU rows are written on later fence harvest."""
    if len(host) != len(gpu) or int(host[-1]['host_tick_end']) != 380:
        raise ValueError('Incomplete host/GPU stream or missing tick 380')
    sample = []
    previous = None
    for h, g in zip(host, gpu, strict=True):
        begin, end = int(h['host_tick_begin']), int(h['host_tick_end'])
        if h['frame'] != g['frame'] or end < begin or (previous is not None and begin != previous):
            raise ValueError(f'Frame/tick discontinuity at renderer frame {h["frame"]}')
        previous = end
        if not 60 <= end < 360:
            continue
        for row in (h, g):
            if (int(row['render_width']), int(row['render_height'])) != SIZE:
                raise ValueError('Render dimensions differ from the reference')
        if any(int(v) != 1 for v in (h['host_timings_present'], h['host_views'], g['views'])):
            raise ValueError('Expected measured single-player frames')
        if end - begin != int(h['host_match_step_calls']):
            raise ValueError(f'Tick and step counters disagree at renderer frame {h["frame"]}')
        values = {k: float(g[k] if k.startswith('gpu_') else h[k]) for k in METRICS}
        if any(not math.isfinite(x) or x < 0 for x in values.values()) or not values['interval_ms']:
            raise ValueError('Invalid timing sample')
        sample.append(dict(values, frame=int(h['frame']), tick=end, steps=end - begin))
    if not sample:
        raise ValueError('Empty tick window')
    return sample


def stats(rows):
    def values(key):
        data = sorted(r[key] for r in rows)
        return [statistics.fmean(data), statistics.median(data), data[math.ceil(.95 * len(data)) - 1],
                data[math.ceil(.99 * len(data)) - 1], data[-1]]
    return {k: values(k) for k in METRICS}


def slow_frames(rows, limit=8):
    """Keep bounded context for the slowest renderer start-to-start intervals.

    The renderer clock is sampled on entry. Work submitted by the preceding
    frame and the host work for this frame may overlap. Preserve both sides
    without adding times that may describe the same part of the interval.
    """
    ordered = sorted(range(len(rows)), key=lambda i: -rows[i]['interval_ms'])
    indices = ordered[:limit]
    # Retain double updates even when there are many slow single updates.
    indices.extend(i for i in [j for j in ordered if rows[j]['steps'] > 1][:limit] if i not in indices)
    return [dict(frame=rows[i]['frame'], tick_begin=rows[i]['tick'] - rows[i]['steps'],
                 tick_end=rows[i]['tick'], interval_ms=rows[i]['interval_ms'],
                 previous=rows[i - 1] if i else None, current=rows[i],
                 following=rows[i + 1] if i + 1 < len(rows) else None) for i in indices]


def summarize(rows):
    groups = {}
    for row in rows:
        groups.setdefault(row['steps'], []).append(row)
    metrics = stats(rows)
    slowest = [r for r in rows if r['interval_ms'] >= metrics['interval_ms'][3]]
    return dict(frames=len(rows), fps=1000 / metrics['interval_ms'][0],
                over_16_67_ms=sum(r['interval_ms'] > 16.67 for r in rows),
                over_60hz_budget=sum(r['interval_ms'] > 1000 / 60 for r in rows),
                ticks_advanced=sum(r['steps'] for r in rows), stats=metrics,
                at_or_above_p99=dict(frames=len(slowest), multiple_ticks=sum(r['steps'] > 1 for r in slowest),
                                     stats=stats(slowest)),
                by_tick_count={str(k): dict(count=len(g), **stats(g)) for k, g in sorted(groups.items())})


def workload(runtime, maps, folder, scratch, map_name='zanzibar'):
    script = folder / 'movement.tsv'
    script.write_bytes(movement())
    if parity.file_sha256(script) != SCRIPT:
        raise ValueError('Input tape does not match gate201')
    cmd = [str(runtime), '--multiplayer', '--map', str(maps / (map_name + '.map')), '--shared-maps', str(maps),
           '--graphics-mode', 'Original', '--mute', '--viewport', '1920', '1080', '--render-size', '1920', '1080',
           '--hidden', '--local-players', '1', '--mp-starting-weapon', '5', '--mp-input-script', str(script),
           '--mp-capture-tick', '380', '--screenshot', str(folder / 'end.ppm')]
    env = dict(SDL_VIDEODRIVER='x11', SDL_AUDIODRIVER='dummy', SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT='0x0000/0x0000',
               SDL_WINDOW_NO_ACTIVATION_WHEN_SHOWN='1', SDL_WINDOW_ACTIVATE_WHEN_SHOWN='0',
               SDL_WINDOW_ACTIVATE_WHEN_RAISED='0', HALO2_MENU_FOG_SEED='1',
               HALO2_RENDER_TIMINGS=str(folder / 'host.tsv'), HALO2_RENDER_GPU_TIMINGS=str(folder / 'gpu.tsv'),
               HALO2_PIPELINE_CACHE_DIRECTORY=str(scratch / 'vulkan-cache'),
               __GL_SHADER_DISK_CACHE_PATH=str(scratch / 'nvidia-cache'), MESA_SHADER_CACHE_DIR=str(scratch / 'mesa-cache'),
               HALO2_PSTENCIL_CAPTURE_PRESENT_MODE='immediate')
    for name in ('CACHE', 'DATA', 'STATE', 'CONFIG'):
        env[f'XDG_{name}_HOME'] = str(folder / name)
    return cmd, env


def cpu_load():
    counters = Path('/proc/stat')
    if not counters.is_file():
        return None
    with counters.open() as stream:
        times = list(map(int, stream.readline().split()[1:9]))
    return sum(times), sum(times[3:5])


def inline_controls(role):
    if role == 'whole_banks':
        return {'HALO2_REFERENCE_MATERIAL_BANK_WRITES': '1'}
    if role == 'serial_workers':
        return {'HALO2_REFERENCE_SERIAL_POOL': '1'}
    if role == 'inline':
        return dict(INLINE)
    if role.startswith('inline_'):
        stage = role.removeprefix('inline_')
        if stage not in STAGES:
            raise ValueError('Unknown inline control ' + stage)
        return {'HALO2_REFERENCE_INLINE_' + stage.upper(): '1'}
    return {}


def handoff_basis(counts):
    """Old logs combined startup, deadline recovery and following-command steps."""
    if counts.get('handoff_version') == 2:
        return 'display_ticks_and_post_ready_steps'
    if 'handoff_version' in counts or any(key.startswith(('command_stepped_', 'command_idle_', 'post_ready_'))
                                          for key in counts):
        raise ValueError('Missing or unsupported handoff version')
    if any(key.startswith(('stepped_', 'repeated_')) for key in counts):
        return 'legacy_loop_steps'
    return 'aggregate_only'


def handoff(log, samples, role):
    """Read actual wall-clock handoff intervals on a fixed gameplay tape."""
    lines = [line for line in log.splitlines() if 'Local preparation frames=' in line]
    if len(lines) != 1:
        raise ValueError('Missing or duplicate preparation counters')
    counts = {}
    for item in lines[0].split('Local preparation ', 1)[1].split():
        match = re.fullmatch(r'([a-z0-9_]+)=(\d+)', item)
        if not match or match[1] in counts:
            raise ValueError('Malformed or duplicate preparation counter')
        counts[match[1]] = int(match[2])
    # There is one final endpoint display, independent of sample count.
    frames = 378 * samples + 1
    if (counts.get('frames') != frames or counts.get('steps') != 379
            or counts.get('independent_packets') != frames - 1
            or 'overlap_ns' not in counts
            or not 0 < counts.get('independent_ns', 0) <= counts.get('prepare_ns', 0)):
        raise ValueError('Incomplete independent preparation')
    metrics = dict(release_ms=(counts['prepare_ns'] - counts['independent_ns']) / frames / 1e6,
                   prepare_ms=counts['prepare_ns'] / frames / 1e6,
                   overlap_ms_per_step=counts['overlap_ns'] / counts['steps'] / 1e6)
    basis = handoff_basis(counts)

    def groups(names, first_count, prefix=''):
        observed = [counts.get(name + '_frames') for name in names]
        if observed != [first_count, frames - first_count]:
            raise ValueError('Missing or misclassified fixed handoff')
        for name, n in zip(names, observed, strict=True):
            for stage in ('release', 'ready', 'prepare'):
                key = f'{name}_{stage}'
                total = counts.get(key + '_ns')
                if total is None or (not n and total):
                    raise ValueError('Invalid handoff duration')
                if n:
                    metrics[prefix + key + '_ms'] = total / n / 1e6
            if counts[name + '_release_ns'] > min(counts[name + '_ready_ns'], counts[name + '_prepare_ns']):
                raise ValueError('Preparation or command completed before release')
        for stage, expected in (('release', counts['prepare_ns'] - counts['independent_ns']),
                                ('ready', counts.get('ready_ns')), ('prepare', counts['prepare_ns'])):
            if expected is not None and sum(counts[f'{name}_{stage}_ns'] for name in names) != expected:
                raise ValueError('Handoff groups disagree with totals')

    if basis == 'display_ticks_and_post_ready_steps':
        # The first tick was prepared before the first display. The final
        # capture ends without starting another command.
        if counts.get('post_ready_steps') != counts['steps'] - 1 or 'ready_ns' not in counts:
            raise ValueError('Unexpected post-ready gameplay step count')
        groups(('stepped', 'repeated'), counts['steps'], 'display_')
        groups(('command_stepped', 'command_idle'), counts['post_ready_steps'])
    elif basis == 'legacy_loop_steps':
        groups(('stepped', 'repeated'), 378 if samples == 1 else 379)
    elif role != 'reference':
        raise ValueError('Missing candidate command timings')
    if role == 'serial_workers' and counts.get('worker_jobs') != 0:
        raise ValueError('Worker control still dispatched camera jobs')
    return dict(counters=counts, timing_basis=basis, **metrics)


def check_display_handoffs(record, host, samples):
    """Cross-check the whole fixed tape, including startup and the final capture."""
    counts = record['counters']
    if counts.get('handoff_version') != 2:
        return
    steps = [int(row['host_tick_end']) - int(row['host_tick_begin']) for row in host]
    if (len(steps) != counts['frames'] or any(step != int(i % samples == 0) for i, step in enumerate(steps))
            or sum(steps) != counts['stepped_frames'] or sum(steps[1:]) != counts['command_stepped_frames']):
        raise ValueError('Display handoffs disagree with renderer tick endpoints')


def measure(runtime, maps, scratch, number, result, map_name='zanzibar'):
    folder = scratch / f'gate201-motion-1080-{number}'
    folder.mkdir()
    cmd, env = workload(runtime, maps, folder, scratch, map_name)
    if samples := result.get('fixed_samples'):
        cmd.extend(['--mp-reference-tick-cadence', '--mp-reference-render-fraction', '0.5',
                    '--mp-reference-auxiliary-seed', '1'])
        env.update(HALO2_LOCAL_PUBLICATION_STATS='1', HALO2_REFERENCE_RENDER_SAMPLES=str(samples))
    if result.get('frame_latency'):
        env['HALO2_LOCAL_FRAME_TIMINGS'] = str(folder / 'local-frames.tsv')
    if result.get('visible'):
        cmd.remove('--hidden')
    env.update(inline_controls(result['role']))
    inherited = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') and k != 'WAYLAND_DISPLAY'}
    inherited['HALO2_TEST_SCRATCH'] = str(scratch)
    result.update(command=cmd, cwd=str(runtime.parent), env=env, passed=False)
    log = folder / 'runtime.log'
    cpu = cpu_load()
    start = time.monotonic()
    try:
        with log.open('w') as output:
            result['result'] = subprocess.run(cmd, cwd=runtime.parent, env={**inherited, **env}, timeout=300,
                                              stdout=output, stderr=subprocess.STDOUT).returncode
    finally:
        result['wall_seconds'] = time.monotonic() - start
        after = cpu_load()
        if cpu and after and after[0] > cpu[0]:
            result['host_busy_percent'] = 100 * (1 - (after[1] - cpu[1]) / (after[0] - cpu[0]))
        with log.open(errors='replace') as stream:
            result['diagnostics'] = [line.strip()[:240] for line in stream
                                     if line.startswith(('Multiplayer GPU:', 'Render overlap:', 'Capture vehicle:',
                                                         'Local presentation executor:'))][:12]
        if result.get('result') != 0:
            result['tail'] = parity.log_tail(log)
    if result['result'] != 0:
        raise ValueError(f'Runtime exited {result["result"]}')
    markers = result['diagnostics']
    if 'Render overlap: enabled' not in markers or not any(x.startswith('Multiplayer GPU:') for x in markers):
        raise ValueError('Missing renderer or overlap marker')
    if result['role'] != 'reference' and EXECUTOR_MARKER not in markers:
        raise ValueError('Dedicated local presentation executor is missing')
    result['matches_gate201_gpu'] = GPU_MARKER in markers
    if samples:
        result['handoff'] = handoff(log.read_text(errors='replace'), samples, result['role'])
    image = folder / 'end.ppm'
    reason = parity.validate_image(image.read_bytes(), SIZE)
    if reason:
        raise ValueError(reason)
    host, gpu = table(folder / 'host.tsv'), table(folder / 'gpu.tsv')
    sample = window(host, gpu)
    if samples:
        check_display_handoffs(result['handoff'], host, samples)
    spans = slow_frames(sample)
    if result.get('frame_latency'):
        sample = latency.join(folder / 'local-frames.tsv', host, sample, result['role'])
        result['local_latency'] = latency.summary(sample)
        # Bound retention to one joined interval per saved slow frame.
        joined = {row['frame']: row['latency'] for row in sample}
        for span in spans:
            span['local_latency'] = joined[span['frame']]
    result.update(summarize(sample), slow_frames=spans,
                  total_rows=len(host), gpu_rows=len(gpu), image_sha256=parity.file_sha256(image),
                  first_tick=sample[0]['tick'], last_tick=sample[-1]['tick'],
                  first_frame=sample[0]['frame'], last_frame=sample[-1]['frame'], passed=True)
    return sample


def complete_window(frames):
    # The capture clock can advance dozens of ticks on a cold pipeline fill.
    # Retain such a pass in the overall figures, but never count it as an
    # exact pair with an ordinary 300-step pass.
    return frames[0]['tick'] - frames[0]['steps'] == 59 and frames[-1]['tick'] == 359


def paired_passes(roles, passes):
    if any(set(values) != set(roles) for values in passes):
        raise ValueError('Incomplete paired pass')
    selected = [i for i, values in enumerate(passes) if all(complete_window(a) for a in values.values())]
    comparisons = {}
    if selected:
        pooled = {role: summarize([f for i in selected for f in passes[i][role]]) for role in roles}
        for role, control in pooled.items():
            if role == 'candidate':
                continue
            gains = [100 * (statistics.fmean(f['interval_ms'] for f in passes[i][role]) /
                            statistics.fmean(f['interval_ms'] for f in passes[i]['candidate']) - 1)
                     for i in selected]
            comparisons[role] = dict(gain_percent=100 * (pooled['candidate']['fps'] / control['fps'] - 1),
                                     paired_gains_percent=gains, median_gain_percent=statistics.median(gains))
    return dict(attempts=[i+1 for i in selected], pooled=pooled if selected else {}, comparisons=comparisons)


def compare_handoffs(runs, roles, attempts):
    """Compare matched fixed tapes without treating a forced cadence as live FPS."""
    groups = {}
    images = set()
    for run in runs:
        attempt, role = run['attempt'], run['role']
        if not run['complete_window'] or role in groups.setdefault(attempt, {}):
            raise ValueError('Duplicate role or incomplete fixed tape')
        images.add(run['image_sha256'])
        groups[attempt][role] = run['handoff']
    if (set(groups) != set(range(1, attempts + 1))
            or any(set(group) != set(roles) for group in groups.values())):
        raise ValueError('Unmatched handoff attempts')
    if len(images) != 1:
        raise ValueError('Endpoint image differs on fixed handoff tape')
    # Each attempt covers the same number of ticks and displays. Use paired
    # differences to expose run-to-run variance and order sensitivity.
    averages = {}
    comparisons = {}
    bases = {}
    for role in roles:
        # Older JSON reports lack timing_basis. Recover it from the counters,
        # but never pair their mixed-loop metrics with displayed-tick metrics.
        bases[role] = handoff_basis(groups[1][role]['counters'])
        columns = [key for key in groups[1][role] if key not in ('counters', 'timing_basis')]
        for group in groups.values():
            record = group[role]
            if (handoff_basis(record['counters']) != bases[role]
                    or record.get('timing_basis', bases[role]) != bases[role]
                    or record.keys() - {'counters', 'timing_basis'} != set(columns)):
                raise ValueError('Handoff version or metrics changed between attempts')
        averages[role] = {k: statistics.fmean(g[role][k] for g in groups.values()) for k in columns}
    for role, columns in averages.items():
        if role == 'candidate':
            continue
        comparisons[role] = {}
        candidate = averages['candidate']
        if bases[role] == bases['candidate'] and columns.keys() != candidate.keys():
            raise ValueError('Unmatched handoff metrics')
        for key in columns:
            if bases[role] != bases['candidate'] and key not in ('release_ms', 'prepare_ms', 'overlap_ms_per_step'):
                continue
            differences = [g[role][key] - g['candidate'][key] for g in groups.values()]
            comparisons[role][key] = dict(paired_savings=differences, mean_savings=statistics.fmean(differences),
                                           median_savings=statistics.median(differences))
    return dict(image_sha256=images.pop(), timing_basis=bases, means=averages, comparisons=comparisons)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--runtime', type=Path, required=True)
    parser.add_argument('--reference-runtime', type=Path, help='Alternate reference/candidate, then reverse each pass')
    parser.add_argument('--inline-workers', action='store_true',
                        help='Also run the candidate with sample, camera, shadow, unit skin and scene jobs inline')
    parser.add_argument('--serial-workers', action='store_true',
                        help='Also run with the native worker pool disabled, retaining the display executor')
    parser.add_argument('--fixed-samples', choices=(1, 2), type=int,
                        help='Measure command handoff on one or two displays per tick. This changes the frame clock.')
    parser.add_argument('--inline-only', action='append', choices=STAGES, default=[],
                        help='Add a comparator with this one inline switch. Repeat for separate comparators. '
                             'Camera and world jobs include their dependent stages.')
    parser.add_argument('--whole-banks', action='store_true',
                        help='Repeat the same binary with the earlier whole material bank write policy.')
    parser.add_argument('--warmup', action='store_true',
                        help='Run each mode once before the timed passes. Retain the warmup metrics separately')
    parser.add_argument('--report-output', type=Path, required=True)
    parser.add_argument('--maps', type=Path, default=parity.MAPS)
    parser.add_argument('--map-name', choices=MAP_HASHES, default='zanzibar',
                        help='Use the same tape on a pinned map. Zanzibar is the gate201 reference.')
    parser.add_argument('--runs', type=int, choices=range(1, 11), default=1, help='Passes per executable or mode')
    parser.add_argument('--frame-latency', action='store_true',
                        help='Join local display and following command timings for the candidate and same-binary '
                             'controls. Supports the normal clock or fixed samples. Older reference binaries are skipped.')
    parser.add_argument('--visible', action='store_true',
                        help='Show a real local window during measured runs. Warmups stay hidden.')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or not os.environ.get('DISPLAY'):
        parser.error('Run with tools/run_test.py and an X11 DISPLAY')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve(strict=True)
    runtime, maps = args.runtime.resolve(strict=True), args.maps.resolve(strict=True)
    map_path = maps / (args.map_name + '.map')
    map_hash = MAP_HASHES[args.map_name]
    if parity.file_sha256(map_path) != map_hash:
        parser.error(f'{map_path.name} differs from the reference')
    roles = {}
    if args.reference_runtime:
        roles['reference'] = args.reference_runtime.resolve(strict=True)
    if args.inline_workers:
        roles['inline'] = runtime
    if args.serial_workers:
        roles['serial_workers'] = runtime
    for stage in args.inline_only:
        roles['inline_' + stage] = runtime
    if args.whole_banks:
        roles['whole_banks'] = runtime
    roles['candidate'] = runtime
    hashes = {path: parity.file_sha256(path) for path in set(roles.values())}
    report = dict(runtime_sha256=hashes[runtime], map_name=args.map_name, map_sha256=map_hash, script=SCRIPT,
                  harness_sha256=parity.file_sha256(__file__), display=os.environ['DISPLAY'], ticks=[60, 360],
                  inline_controls={role: inline_controls(role) for role in roles if inline_controls(role)},
                  fixed_samples=args.fixed_samples,
                  capture_tick=380, stat_order=['mean', 'median', 'p95', 'p99', 'max'],
                  visible=args.visible, warmup=[], runs=[], passed=False)
    args.report_output.parent.mkdir(parents=True, exist_ok=True)
    rows = {role: [] for role in roles}
    passes = []
    try:
        for i in range(-int(args.warmup), args.runs):
            current = {}
            for role in (reversed(roles) if i % 2 else roles):
                path = roles[role]
                result = dict(role=role, attempt=i+1, runtime_sha256=hashes[path], visible=args.visible and i >= 0,
                              fixed_samples=args.fixed_samples)
                if args.frame_latency and role != 'reference':
                    result['frame_latency'] = True
                report['warmup' if i < 0 else 'runs'].append(result)
                current[role] = measure(path, maps, scratch, len(report['warmup']) + len(report['runs']), result,
                                        args.map_name)
                result['complete_window'] = complete_window(current[role])
                if i >= 0:
                    rows[role].extend(current[role])
                attempt = 'warmup' if i < 0 else str(i + 1)
                print(f'{role} {attempt} {result["fps"]:.3f} FPS, {result["frames"]} frames, '
                      f'{result["ticks_advanced"]} steps, GPU mean {result["stats"]["gpu_total_ms"][0]:.3f} ms',
                      flush=True)
            if i >= 0:
                passes.append(current)
        if any(parity.file_sha256(path) != digest for path, digest in hashes.items()):
            raise ValueError('Runtime changed during the measurement')
        if parity.file_sha256(map_path) != map_hash:
            raise ValueError('Map changed during the measurement')
        devices = {line for run in report['warmup'] + report['runs']
                   for line in run['diagnostics'] if line.startswith('Multiplayer GPU:')}
        if len(devices) != 1:
            raise ValueError('GPU changed between measurement passes')
        report['matches_gate201_gpu'] = GPU_MARKER in devices
        report['pooled'] = {role: summarize(values) for role, values in rows.items()}
        report['complete_pairs'] = paired_passes(roles, passes)
        if args.fixed_samples:
            report['handoffs'] = compare_handoffs(report['runs'], roles, args.runs)
        if args.frame_latency:
            report['frame_latency'] = {
                'parser_sha256': parity.file_sha256(latency.__file__),
                'basis': 'Previous draw submission through current draw submission on the CPU clock',
                'interval_parts': [key + '_ms' for key in latency.INTERVAL],
                'command_overrun_parts': ['exposed_' + key + '_ms' for key in latency.COMMAND],
                'scope': ('The preceding display releases the command for this frame. Command overrun begins '
                          'after display cleanup. Step, worker and GPU times can overlap these wall times. '
                          'Renderer intervals are measured separately on entry.'),
                'pooled': {role: latency.summary(values, detailed=True)
                           for role, values in rows.items() if role != 'reference'},
            }
        candidate = report['pooled']['candidate']
        report['candidate_gain_percent'] = {
            role: 100 * (candidate['fps'] / data['fps'] - 1)
            for role, data in report['pooled'].items() if role != 'candidate'}
        report['passed'] = True
    except Exception as exc:
        report['error'] = str(exc)
        raise
    finally:
        payload = json.dumps(report, indent=1, allow_nan=False).replace(str(scratch), '@HALO2_TEST_SCRATCH@')
        args.report_output.write_text(payload + '\n')


if __name__ == '__main__':
    main()
