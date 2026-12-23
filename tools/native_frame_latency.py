"""Join local executor timings to the renderer tape after both owners have completed."""
import csv
import math
import statistics

FIELDS = """host_frame host_tick_begin host_tick_end display_begin_ns released_ns
submit_ns draw_end_ns display_end_ns joined_ns command_begin_ns
audio_end_ns feedback_end_ns command_ready_ns command_end_ns pre_display_steps
pre_display_step_ns post_ready_steps post_ready_step_ns post_ready_exposed_ns prepare_overlap_ns
draw_overlap_ns sample_jobs sample_compute_ns sample_wait_ns sample_overlap_ns
sample_retries camera_jobs worker_jobs camera_batch_ns camera_wait_ns
camera_compute_ns scene_camera_batches scene_camera_jobs scene_camera_retries scene_camera_overlap_ns""".split()

# Only these disjoint parts partition an interval. A GPU timestamp,
# concurrently running command or sum of worker CPU times cannot be added.
INTERVAL = ('draw_call', 'display_cleanup', 'command_overrun', 'join_wait',
            'before_display', 'display_prefix', 'post_release_prepare')
COMMAND = ('wake', 'audio', 'feedback', 'retire_inputs', 'advance')
COUNTERS = ('pre_display_steps', 'post_ready_steps', 'sample_jobs', 'sample_retries',
            'camera_jobs', 'worker_jobs', 'scene_camera_batches', 'scene_camera_jobs', 'scene_camera_retries')


def read(path, host, role):
    with path.open() as stream:
        reader = csv.DictReader(stream, delimiter='\t')
        if reader.fieldnames != FIELDS:
            raise ValueError('Wrong local frame timing columns')
        rows = []
        for item in reader:
            if None in item or any(value is None or not value.isascii() or not value.isdigit()
                                   for value in item.values()):
                raise ValueError('Invalid local frame timing field')
            rows.append({key: int(value) for key, value in item.items()})
    if not rows or len(rows) != len(host):
        raise ValueError('Local frame count disagrees with renderer host rows')
    previous = None
    for row, h in zip(rows, host, strict=True):
        frame = row['host_frame']
        if any(row[key] != int(h[key]) for key in ('host_frame', 'host_tick_begin', 'host_tick_end')):
            raise ValueError(f'Local timing lost renderer host frame {frame}')
        if previous and (frame != previous['host_frame'] + 1 or
                         row['host_tick_begin'] != previous['host_tick_end'] or
                         row['display_begin_ns'] < previous['joined_ns'] + row['pre_display_step_ns']):
            raise ValueError(f'Local frame continuity lost at {frame}')
        # The command released on frame N feeds display N+1. Extra deadlines
        # can run between the join and the next display, including startup.
        steps = row['pre_display_steps'] + (previous['post_ready_steps'] if previous else 0)
        if (steps != row['host_tick_end'] - row['host_tick_begin'] or
                steps != int(h['host_match_step_calls'])):
            raise ValueError(f'Local command and displayed ticks disagree at {frame}')
        if not (row['display_begin_ns'] <= row['released_ns'] <= row['submit_ns'] <= row['draw_end_ns']
                <= row['display_end_ns'] <= row['joined_ns'] and
                row['released_ns'] <= row['command_begin_ns'] <= row['audio_end_ns'] <= row['feedback_end_ns']
                <= row['command_ready_ns'] <= row['command_end_ns'] <= row['joined_ns']):
            raise ValueError(f'Unordered local frame timestamps at {frame}')
        if (row['worker_jobs'] > row['camera_jobs'] or row['scene_camera_jobs'] > row['camera_jobs'] or
                row['scene_camera_retries'] > row['scene_camera_jobs'] or
                row['sample_retries'] > row['sample_jobs'] or row['sample_overlap_ns'] > row['sample_compute_ns'] or
                row['camera_wait_ns'] > row['camera_batch_ns'] or
                (role == 'serial_workers' and row['worker_jobs'])):
            raise ValueError(f'Inconsistent local job counters at {frame}')
        if ((not row['pre_display_steps'] and row['pre_display_step_ns']) or
                (not row['post_ready_steps'] and row['post_ready_step_ns']) or
                row['post_ready_step_ns'] > row['command_end_ns'] - row['command_ready_ns'] or
                row['post_ready_exposed_ns'] > max(0, row['command_end_ns'] -
                                                  max(row['command_ready_ns'], row['display_end_ns'])) or
                row['prepare_overlap_ns'] + row['draw_overlap_ns'] + row['post_ready_exposed_ns']
                > row['post_ready_step_ns']):
            raise ValueError(f'Inconsistent local step intervals at {frame}')
        previous = row
    return rows


def pair(previous, current, interval_ms):
    """Partition submit-to-submit elapsed time. Clip command phases at the actual display end."""
    end, command = previous['display_end_ns'], previous['command_end_ns']
    gap = current['submit_ns'] - previous['submit_ns']
    parts = (
        previous['draw_end_ns'] - previous['submit_ns'],
        end - previous['draw_end_ns'],
        max(0, command - end),
        previous['joined_ns'] - max(command, end),
        current['display_begin_ns'] - previous['joined_ns'],
        current['released_ns'] - current['display_begin_ns'],
        current['submit_ns'] - current['released_ns'],
    )
    phases = [previous[k + '_ns'] for k in ('released', 'command_begin', 'audio_end', 'feedback_end',
                                             'command_ready', 'command_end')]
    exposed = [max(0, stop - max(start, end)) for start, stop in zip(phases, phases[1:])]
    if min(parts) < 0 or sum(parts) != gap or sum(exposed) != parts[2]:
        raise ValueError('Local frame intervals do not cover the measured gap')
    ms = {key + '_ms': duration / 1e6 for key, duration in zip(INTERVAL, parts, strict=True)}
    for name, start, stop, tail in zip(COMMAND, phases[:-1], phases[1:], exposed, strict=True):
        ms[name + '_ms'] = (stop - start) / 1e6
        ms['exposed_' + name + '_ms'] = tail / 1e6
    for key in ('post_ready_step', 'post_ready_exposed', 'prepare_overlap', 'draw_overlap'):
        ms[key + '_ms'] = previous[key + '_ns'] / 1e6
    for key in ('pre_display_step', 'sample_compute', 'sample_wait', 'sample_overlap',
                'camera_batch', 'camera_wait', 'camera_compute', 'scene_camera_overlap'):
        ms[key + '_ms'] = current[key + '_ns'] / 1e6
    return dict(host_frame=current['host_frame'], previous_host_frame=previous['host_frame'],
                submit_interval_ms=gap / 1e6, renderer_minus_submit_ms=interval_ms - gap / 1e6,
                **ms, **{key: (previous if key == 'post_ready_steps' else current)[key] for key in COUNTERS})


def join(path, host, sample, role):
    rows = read(path, host, role)
    joined = []
    for row in sample:
        frame = row['frame']
        if frame < 1 or frame >= len(rows) or frame != int(host[frame]['frame']):
            raise ValueError('No preceding local command for measured renderer frame')
        info = pair(rows[frame - 1], rows[frame], row['interval_ms'])
        joined.append(dict(row, latency=info))
    return joined


def summary(rows, detailed=False):
    """Aggregate after joining each run separately, never across run boundaries."""
    def group(items):
        result = dict(frames=len(items), command_late=sum(r['command_overrun_ms'] > 0 for r in items))
        result['counts'] = {key: sum(r[key] for r in items) for key in COUNTERS}
        measures = {}
        for key in items[0]:
            if not key.endswith('_ms'):
                continue
            data = sorted(r[key] for r in items)
            mean = statistics.fmean(data)
            measures[key] = ([mean, statistics.median(data), data[math.ceil(.95 * len(data)) - 1],
                              data[math.ceil(.99 * len(data)) - 1], data[-1]] if detailed else mean)
        result['stats' if detailed else 'means'] = measures
        return result

    measured = [row['latency'] for row in rows]
    result = group(measured)
    if detailed:
        groups = {}
        for row in rows:
            groups.setdefault(row['steps'], []).append(row['latency'])
        result['by_tick_count'] = {str(steps): group(items) for steps, items in sorted(groups.items())}
        p99 = sorted(row['interval_ms'] for row in rows)[math.ceil(.99 * len(rows)) - 1]
        result['at_or_above_p99'] = group([row['latency'] for row in rows if row['interval_ms'] >= p99])
    return result
