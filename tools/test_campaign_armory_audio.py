#!/usr/bin/env python3
"""Capture native audio scheduling and callback receipts on the authored Armory route."""

import argparse
from collections import defaultdict
import json
import os
from pathlib import Path
import re
import subprocess

from physics_test_cache import runtime_cache, runtime_map
from test_campaign_armory_cinematic import CAIRO, CAIRO_SHA256, CONTROLS, CONTROLS_SHA256, JOHNSON_CUES, JOHNSON_SCENE
from test_campaign_new_game_runtime import ARMORY, parse_campaign_lines, sha
from validate_weapon_runtime_tu15 import private_display


ROOT = Path(__file__).resolve().parents[1]
WAYPOINT_TICKS = 12000
ARMORY_SHA256 = '37022bb3b9afa554a8566a065111fcf095a5b23f073b8922b935d1ceb47b4af1'
# Original and MCC scenario syntax both use these opening and tram sequences.
# These are the salted tag datums in the authenticated prepared MCC Armory.
OPENING = (3877111202, 3877176739, 3877242276, 3877307813, 3877373350)
OPENING_LANGUAGE_TICKS = (104, 107, 93, 75)
TRAM = (3879142849, 3879470534, 3879536071, 3879601608, 3879667145, 3879732682, 3879798219)
MUSIC = 3879208386
MUSIC_PATH = r'scenarios\solo\01a_tutorial\01a_music\01a_01'
# The score's Classic body sound (prepared MCC Armory datum).
MUSIC_BODY = 0xE73B05C5
AMBIENT_PCM = 3880191441
# The five snd! detail sounds of the looping sound playing in Cairo's
# starting cluster (prepared MCC Cairo datums). The original 18E970
# background-sound owner schedules them at authored random intervals.
CAIRO_AMBIENT_DETAILS = frozenset((2251105266, 2251301877, 2251367414, 2251432951, 2251498488))
FRAMES_PER_TICK = 1600
PRESENTATION_RATE = 48000
FRAME_TRACE_PRECISION = 1e-6
TRACE_LIMIT = 16384
AUTHORED_IMPULSE_STOPS = {
    'authored_stop': 'authored impulse stop',
    'authored_restart': 'authored impulse restart',
}
TRACE_ROWS = {
    'Script audio packet: ': 'packets',
    'Script voice: ': 'voice_positions',
    'Script audio stop: ': 'explicit_stops',
    'Script audio retired: ': 'retirements',
    'Script audio loop: ': 'loop_events',
    # The World's loop pool (18D220/18D2C0) requesting a scripted loop's stop.
    'Script audio loop stop: ': 'loop_stop_requests',
    'Script audio ambience: ': 'ambient_events',
    'Script audio clock: ': 'script_clocks',
    # The campaign World's own requests: footsteps, foley, devices, effects.
    'Source audio packet: ': 'source_packets',
}


def fields(text):
    return {
        key: int(value) if value.lstrip('-').isdigit() else value
        for key, value in re.findall(r'(\w+)=([^ ]+)', text)
    }


def observe(lines):
    source = parse_campaign_lines(lines)
    rows = defaultdict(list)
    for line_no, line in enumerate(lines, 1):
        for prefix, name in TRACE_ROWS.items():
            if line.startswith(prefix):
                rows[name].append(dict(line=line_no, **fields(line[len(prefix):])))
                break
        else:
            if line.startswith(('Looping sound: ', 'Script: ', 'Script call: ', 'SDL audio driver: ',
                                'Audio mixed_frames=', 'Authored scripted audio mixed_frames=',
                                'Rendered ', 'Campaign live input complete: ')):
                rows['markers'].append(dict(line=line_no, text=line))
            if line.startswith(('Campaign loop sound ', 'Campaign source sound ')):
                rows['loop_sound_gaps'].append(dict(line=line_no, text=line[:1000]))
            if line.startswith(('Audio fault: ', 'Audio layout: ', 'Scripted audio layout: ',
                                'Audio unavailable: ', 'Campaign ambience: ', 'Campaign object audio: ',
                                'Script audio retirement observation unavailable', 'error: ')):
                rows['errors'].append(dict(line=line_no, text=line[:1000]))
    ending = next((row for row in reversed(source['source_status'])
                   if row['scenario'] == ARMORY and row['level_finished']), None)
    excess = {name: len(items) for name, items in rows.items() if len(items) > TRACE_LIMIT}
    bounded = {name: items[:TRACE_LIMIT] for name, items in rows.items()}
    return dict(**source, **bounded, armory_ending=ending, trace_limit_exceeded=excess)


def identity(row):
    return row['sound'], row['owner'], row['voice']


def cue_sequence(report, sounds):
    selected = [row for row in report.get('packets', []) if row['sound'] in sounds]
    ordered = tuple(row['sound'] for row in selected) == sounds
    return selected if ordered else []


def source_frame_extent(packet):
    return packet['packet_frames'] * PRESENTATION_RATE / packet.get('pcm_rate', PRESENTATION_RATE)


def source_pcm_ticks(packet):
    rate = packet.get('pcm_rate', PRESENTATION_RATE)
    return packet['packet_frames'] * PRESENTATION_RATE // (rate * FRAMES_PER_TICK)


def check_cues(report, cues):
    positions, retirements = defaultdict(list), defaultdict(list)
    for row in report.get('voice_positions', []):
        positions[identity(row)].append(row)
    for row in report.get('retirements', []):
        retirements[identity(row)].append(row)
    milestones = []
    for packet in cues:
        first = next(iter(positions[identity(packet)]), {})
        retired = next(iter(retirements[identity(packet)]), {})
        first_frame = first.get('first_device_frame')
        first_presentation = retired.get('first_presentation_frame')
        last_frame = retired.get('last_device_frame')
        last_presentation = retired.get('last_presentation_frame')
        endpoints_delivered = 'last_device_frame' in retired or 'last_presentation_frame' in retired
        output_frames = retired.get('output_frames', 0)
        endpoints_valid = (
            not endpoints_delivered or
            (all(isinstance(frame, int) for frame in (first_frame, first_presentation, last_frame, last_presentation))
             and last_frame - first_frame + 1 >= output_frames
             and last_presentation - first_presentation + 1 >= output_frames)
        )
        volume = first.get('volume_hundredths_db')
        onset_ticks = first.get('tick', -1) - packet['tick']
        final_packet_frames = retired.get('packet_frames')
        milestones.append(dict(
            sound=packet['sound'], tick=packet['tick'], owner=packet['owner'],
            onset_ticks=onset_ticks, first_device_frame=first_frame,
            first_presentation_frame=first_presentation,
            last_device_frame=last_frame, last_presentation_frame=last_presentation,
            volume_hundredths_db=volume,
            source_frames=retired.get('source_frames'), output_frames=output_frames,
            packet_frames=packet['packet_frames'], pcm_rate=packet.get('pcm_rate', PRESENTATION_RATE),
            complete=(packet['packet_frames'] > 0 and 0 <= onset_ticks <= 4
                      and isinstance(volume, int) and volume > -10000
                      and isinstance(first_frame, int) and first_frame == retired.get('first_device_frame')
                      and isinstance(first_presentation, int)
                      and retired.get('accounted') == 1 and retired.get('status') == 0
                      and isinstance(final_packet_frames, int) and 0 < final_packet_frames <= packet['packet_frames']
                      and abs(float(retired.get('source_frames', -1)) - source_frame_extent(packet)) <= FRAME_TRACE_PRECISION
                      and output_frames > 0 and endpoints_valid),
        ))
    return milestones


def qualifies_voice_group(cues):
    return (bool(cues) and all(row['complete'] and row['owner'] != 0xffffffff for row in cues)
            and len({row['owner'] for row in cues}) == 1
            and all(a['first_presentation_frame'] < b['first_presentation_frame']
                    for a, b in zip(cues, cues[1:])))


def selected_clock(report, packet):
    operands = ('tick', 'sound', 'pitch_range', 'permutation')
    return next((row for row in report.get('script_clocks', [])
                 if all(row.get(key) == packet[key] for key in operands)), {})


def impulse_playback(report):
    retirements = {identity(row): row for row in report.get('retirements', [])}
    stops = {(row['sound'], row['voice']): row for row in report.get('explicit_stops', [])}
    packets = report.get('packets', [])
    consumed = 0
    truncated, unretired = [], []
    for packet in packets:
        retirement = retirements.get(identity(packet))
        if retirement is None:
            unretired.append(dict(tick=packet['tick'], sound=packet['sound'], voice=packet['voice']))
            continue
        if retirement.get('output_frames', 0) > 0 and isinstance(retirement.get('first_device_frame'), int):
            consumed += 1
        if float(retirement.get('source_frames', 0)) + FRAME_TRACE_PRECISION < source_frame_extent(packet):
            stop = stops.get((packet['sound'], packet['voice']), {})
            reason = AUTHORED_IMPULSE_STOPS.get(stop.get('reason', 'authored_stop')) if stop else None
            truncated.append(dict(tick=packet['tick'], sound=packet['sound'], voice=packet['voice'],
                                  packet_frames=packet['packet_frames'], source_frames=retirement.get('source_frames'),
                                  status=retirement.get('status'), stop_tick=stop.get('tick'),
                                  source_frames_at_stop=stop.get('source_frames'),
                                  reason=reason or 'unattributed audio retirement'))
    return dict(packets=len(packets), consumed=consumed, truncated=truncated, unretired=unretired)


def level_trace(report, scenario):
    starts = report.get('initial_scenarios', [])
    for index, start in enumerate(starts):
        if start['scenario'] == scenario:
            # The old audio device can retire voices after the next-scenario
            # announcement. The following scenario's actual start owns the reset.
            limit = starts[index + 1]['line'] if index + 1 < len(starts) else float('inf')
            return {key: [row for row in report.get(key, []) if start['line'] <= row['line'] < limit]
                    for key in (*TRACE_ROWS.values(), 'markers')}
    return {}


def script_calls(trace):
    return [fields(row['text'].removeprefix('Script call: '))
            for row in trace.get('markers', []) if row['text'].startswith('Script call: ')]


def rendered_frames(trace):
    return next((int(match[1]) for row in trace.get('markers', [])
                 if (match := re.fullmatch(r'Rendered (\d+) frames', row['text']))), None)


def cairo_receipt(report, finished_at, completion):
    cairo = level_trace(report, CAIRO)
    starts = report.get('initial_scenarios', [])
    transitions = report.get('natural_next_scenarios', [])
    ending = report.get('armory_ending') or {}
    handoff = ([row['scenario'] for row in starts] == [ARMORY, CAIRO]
               and len(transitions) == 1 and transitions[0]['scenario'] == CAIRO and bool(ending)
               and starts[1]['tick'] == 0
               and starts[0]['line'] < ending['line'] < transitions[0]['line'] < starts[1]['line']
               and all(row['difficulty'] == starts[0]['difficulty'] for row in starts + transitions))
    final = next((row for row in reversed(report.get('source_status', []))
                  if row['scenario'] == CAIRO and row['phase'] == 'status'), None)
    scene_calls = [row for row in script_calls(cairo) if row['name'] in JOHNSON_SCENE]
    cues = check_cues(cairo, cue_sequence(cairo, tuple(JOHNSON_CUES)))
    for cue in cues:
        cue['name'] = JOHNSON_CUES[cue['sound']]
    scene_executed = tuple(row['name'] for row in scene_calls) == JOHNSON_SCENE
    cues_in_scene = (scene_executed and bool(cues) and scene_calls[0]['tick'] < scene_calls[1]['tick']
                     < cues[0]['tick'] < cues[-1]['tick'] < scene_calls[-1]['tick']
                     and all(a['tick'] < b['tick'] for a, b in zip(cues, cues[1:])))
    frames = rendered_frames(cairo)
    details = [row for row in cairo.get('ambient_events', [])
               if row.get('sound') in CAIRO_AMBIENT_DETAILS and row.get('packet_frames', 0) > 0]
    checks = {
        'natural_armory_to_cairo': handoff,
        'cairo_first_johnson_scene_executed': scene_executed,
        'cairo_four_johnson_voices_reach_callback': cues_in_scene and qualifies_voice_group(cues),
        'cairo_replay_completed': bool(
            completion and final and finished_at is not None and frames
            and int(completion[1]) == finished_at + final['tick'] == WAYPOINT_TICKS
            and int(completion[2]) == final['tick'] >= 565
            and int(completion[3]) == frames and int(completion[4]) == 0),
        'cairo_ambience_details_reach_callback': len({row['sound'] for row in details}) >= 2,
    }
    return dict(checks=checks, scene_calls=scene_calls, johnson_dialogue=cues, rendered_frames=frames,
                ambience_detail_packets=len(details),
                ambience_detail_sounds=sorted({row['sound'] for row in details}))


def score_playback_and_fade(armory, music, ordered):
    if not ordered or music[0].get('tracks') != 1 or music[0].get('flags') != 262:
        return False
    if music[0].get('owner') != 'pool':
        return (music[1].get('track') == 0 and music[1].get('fade_milliseconds') == 10000
                and float(music[1].get('source_frames', -1)) > 0)
    # The World's pool owns the score: its stop request carries the authored
    # fade, and the native loop lane delivered the score body before it.
    stops = [row for row in armory.get('loop_stop_requests', []) if row.get('sound') == MUSIC]
    body = [row for row in armory.get('ambient_events', []) if row.get('sound') == MUSIC_BODY
            and row.get('packet_frames', 0) > 0]
    return (len(stops) == 1 and (stops[0].get('duration_ms') or stops[0].get('track_fade_ms')) == 10000
            and bool(body) and music[0]['line'] < body[0]['line'] < stops[0]['line'])


def qualification(report):
    armory = level_trace(report, ARMORY)
    opening, tram = (cue_sequence(armory, sounds) for sounds in (OPENING, TRAM))
    opening_cues, tram_cues = (check_cues(armory, cues) for cues in (opening, tram))
    source = report.get('source_status', [])
    phase_entries = script_calls(armory)
    look_entries = [row['tick'] for row in phase_entries if row['name'] == 'training_look']
    tram_entries = [row['tick'] for row in phase_entries if row['name'] == 'training_tram']
    timing_deltas = [second['tick'] - first['tick'] - source_pcm_ticks(first)
                     for first, second in zip(opening, opening[1:])]
    opening_clocks = [selected_clock(armory, row).get('remaining_ticks') for row in opening[:-1]]
    clock_deltas = [second['tick'] - first['tick'] - duration
                    for first, second, duration in zip(opening, opening[1:], opening_clocks)
                    if duration is not None]
    ambient = [row for row in armory.get('ambient_events', []) if row.get('sound') == AMBIENT_PCM
               and row.get('bsp') == 0 and row.get('tick', 99) < 28 and row.get('packet_frames', 0) > 0]
    ambient_ids = {identity(row) for row in ambient}
    # The earlier ambience lane loops one buffer (loop=1); the native loop
    # lane streams the authored permutation packets (loop=0). Both qualify.
    ambient_consumed = [row for row in armory.get('retirements', [])
                        if identity(row) in ambient_ids
                        and isinstance(row.get('first_device_frame'), int)
                        and row.get('output_frames', 0) > 0 and float(row.get('source_frames', -1)) > 0]
    legacy_music = [row for row in armory.get('markers', [])
                    if row['text'] == f'Looping sound: {MUSIC_PATH} tracks=1']
    music = [row for row in armory.get('loop_events', []) if row.get('sound') == MUSIC]
    music_ordered = [row.get('action') for row in music] == ['start', 'stop']
    # training_tram starts the score 30 ticks before l01_0010_jon's language
    # duration elapses and stops it after the full l01_0050_jon duration.
    pcm_music_start = tram[0]['tick'] + max(0, source_pcm_ticks(tram[0]) - 30) if tram else None
    pcm_music_stop = tram[-2]['tick'] + source_pcm_ticks(tram[-2]) if tram else None
    music_clock_start = selected_clock(armory, tram[0]).get('remaining_ticks') if tram else None
    music_clock_stop = selected_clock(armory, tram[-2]).get('remaining_ticks') if tram else None
    music_start = tram[0]['tick'] + max(0, music_clock_start - 30) if music_clock_start is not None else None
    music_stop = tram[-2]['tick'] + music_clock_stop if music_clock_stop is not None else None
    terminal_log = [row['text'] for row in report.get('markers', [])] + report.get('log_tail', [])
    completion = next((match for line in reversed(terminal_log)
                       if (match := re.fullmatch(r'Campaign live input complete: steps=(\d+) tick=(\d+) '
                                                 r'frames=(\d+) level_finished=([01])', line))), None)
    rendered = rendered_frames(armory)
    finished_at = (report.get('armory_ending') or {}).get('tick')
    impulses = impulse_playback(armory)
    cairo = cairo_receipt(report, finished_at, completion) if report.get('continue_cairo') else None
    if cairo is not None:
        full_armory = cairo['checks']['natural_armory_to_cairo'] and bool(rendered)
    else:
        full_armory = (len(report.get('initial_scenarios', [])) == 1
                       and report['initial_scenarios'][0]['scenario'] == ARMORY
                       and not report.get('natural_next_scenarios') and completion
                       and int(completion[1]) == int(completion[2]) == finished_at
                       and int(completion[3]) > 0 and int(completion[4]) == 1
                       and (rendered is None or rendered == int(completion[3])))
        if rendered is None and completion:
            rendered = int(completion[3])  # Older standalone receipts only kept the final CLI counter.
    checks = {
        'full_armory_route': bool(report.get('completed_probe') and full_armory),
        'no_content_or_audio_faults': not (report.get('errors') or report.get('script_faults')
                                           or report.get('trace_limit_exceeded')
                                           or any(report.get('content_error_counts', []))
                                           or any(row['script_faults'] for row in source)),
        'armory_impulses_reach_callback': bool(impulses['packets'])
                                         and impulses['consumed'] == impulses['packets'],
        'no_unattributed_armory_impulse_truncation': all(
            row['reason'] in AUTHORED_IMPULSE_STOPS.values() for row in impulses['truncated']),
        'opening_voice_order_and_callback_playback': qualifies_voice_group(opening_cues),
        'opening_authored_inter_cue_timing': (bool(opening) and look_entries == [opening[0]['tick']]
                                             and tuple(opening_clocks) == OPENING_LANGUAGE_TICKS
                                             and clock_deltas == [15, 0, 30, 0]),
        'tram_voice_order_and_callback_playback': qualifies_voice_group(tram_cues),
        'tram_authored_voice_spacing': (bool(tram) and len(tram_entries) == 1 and tram_entries[0] <= tram[0]['tick']
                                        and all(second['tick'] - first['tick'] >= source_pcm_ticks(first)
                                                for first, second in zip(tram, tram[1:]))),
        'tram_score_authored_start_and_stop': (music_ordered and bool(tram)
                                              and music_clock_start == 96 and music_clock_stop == 57
                                              and music[0]['tick'] == music_start and music[1]['tick'] == music_stop
                                              and tram[0]['line'] < music[0]['line'] < tram[1]['line']
                                              and tram[-2]['line'] < music[1]['line'] < tram[-1]['line']),
        'tram_score_callback_playback_and_fade': score_playback_and_fade(armory, music, music_ordered),
        'armory_ambient_callback_playback': bool(ambient_consumed),
        # Footsteps, marine foley and the doors/tram the World requests.
        'armory_world_sounds_reach_callback': len(armory.get('source_packets', [])) >= 100,
    }
    if cairo is not None:
        checks.update(cairo.pop('checks'))
    return dict(checks=checks, passed=all(checks.values()), loop_sound_gaps=report.get('loop_sound_gaps', []),
                armory_world_sound_packets=len(armory.get('source_packets', [])),
                training_dialogue=opening_cues,
                training_language_wait_ticks_native=opening_clocks,
                training_extra_wait_ticks_pcm_control=timing_deltas, training_extra_wait_ticks_native=clock_deltas,
                tram_dialogue=tram_cues, music_trace=music, music_expected_ticks=[music_start, music_stop],
                music_expected_ticks_pcm_control=[pcm_music_start, pcm_music_stop], impulse_playback=impulses,
                rendered_frames=rendered, legacy_music_start=legacy_music,
                ambient_voice_consumption=ambient_consumed, **({'cairo': cairo} if cairo is not None else {}))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--runtime', type=Path)
    parser.add_argument('--mcc-root', type=Path)
    parser.add_argument('--input-report', type=Path, help='Check a previously collected runtime report')
    parser.add_argument('--continue-cairo', action='store_true',
                        help='Replay the natural handoff and check Cairo’s first Johnson cinematic')
    parser.add_argument('--report-output', type=Path, required=True)
    parser.add_argument('--graphics-mode', default='Original', choices=('Original', 'pStencil'))
    parser.add_argument('--timeout', type=int, default=540)
    parser.add_argument('--reference-ambient-lane', action='store_true',
                        help='Replay with HALO2_REFERENCE_CAMPAIGN_AMBIENT_LANE (the earlier BSP ambience lane)')
    parser.add_argument('--reference-no-world-sounds', action='store_true',
                        help='Replay with HALO2_REFERENCE_CAMPAIGN_NO_SOURCE_SOUNDS (World sound requests dropped)')
    args = parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    if args.input_report:
        if args.runtime or args.mcc_root or args.continue_cairo:
            parser.error('Use --input-report alone to recheck its recorded route')
        report = json.loads(args.input_report.read_text())
        return write_report(report, args.report_output)
    if not args.runtime or not args.mcc_root:
        parser.error('Require --runtime and --mcc-root for a live replay')
    if not 1 <= args.timeout <= 1200 or sha(CONTROLS) != CONTROLS_SHA256:
        parser.error('Require the pinned Armory controls and a bounded timeout of 1..1200 seconds')
    owner = Path(os.environ['HALO2_TEST_SCRATCH']).resolve(strict=True)
    runtime = args.runtime.resolve(strict=True)
    maps, _ = runtime_cache(args.mcc_root)
    armory = runtime_map(maps, maps / '01a_tutorial.map')
    if sha(armory) != ARMORY_SHA256:
        parser.error('The authenticated Armory audio fixture changed')
    if args.continue_cairo and sha(runtime_map(maps, maps / '01b_spacestation.map')) != CAIRO_SHA256:
        parser.error('The authenticated Cairo audio fixture changed')
    log = owner / 'runtime.log'
    environment = {key: value for key, value in os.environ.items() if not key.startswith('HALO2_')
                   and key not in ('DISPLAY', 'WAYLAND_DISPLAY', 'XAUTHORITY', 'VK_INSTANCE_LAYERS',
                                   'XDG_ACTIVATION_TOKEN')}
    settings = dict(HALO2_TEST_SCRATCH=str(owner), HALO2_PIPELINE_CACHE_DIRECTORY=str(owner / 'pipelines'),
                    HALO2_PSTENCIL_CAPTURE_PRESENT_MODE='immediate', HALO2_SCRIPT_CALL_TRACE='1',
                    HALO2_SCRIPT_AUDIO_RETIRE_TRACE='1', SDL_VIDEODRIVER='x11', SDL_AUDIODRIVER='dummy')
    if args.reference_ambient_lane:
        settings['HALO2_REFERENCE_CAMPAIGN_AMBIENT_LANE'] = '1'
    if args.reference_no_world_sounds:
        settings['HALO2_REFERENCE_CAMPAIGN_NO_SOURCE_SOUNDS'] = '1'
    environment.update(settings)
    for key in ('XDG_CONFIG_HOME', 'XDG_DATA_HOME', 'XDG_STATE_HOME', 'XDG_CACHE_HOME'):
        environment[key] = str(owner / key.lower())
    command = ['stdbuf', '-oL', '-eL', str(runtime), '--campaign', '--map', str(armory), '--shared-maps',
               str(maps), '--hidden', '--graphics-mode', args.graphics_mode, '--viewport', '720', '405',
               '--render-size', '720', '405', '--campaign-live-input-script', str(CONTROLS), str(WAYPOINT_TICKS)]
    if args.continue_cairo:
        command.append('--campaign-live-input-continue')
    runtime_digest = sha(runtime)
    probe_digest = sha(__file__)
    print(f'Watching owned campaign audio trace {log}', flush=True)
    with private_display(owner) as display, log.open('wb') as output:
        environment['DISPLAY'] = display
        try:
            status = subprocess.run(command, cwd=ROOT, stdout=output, stderr=subprocess.STDOUT,
                                    env=environment, timeout=args.timeout).returncode
        except subprocess.TimeoutExpired:
            status = 124
    lines = log.read_text(errors='replace').splitlines()
    report = observe(lines)
    report.update(runtime=str(runtime), runtime_sha256=runtime_digest, runtime_unchanged=sha(runtime) == runtime_digest,
                  command=command, environment=settings, controls_sha256=CONTROLS_SHA256, armory_sha256=ARMORY_SHA256,
                  probe_sha256=probe_digest,
                  exit_code=status, scratch=str(owner), retained_large_artifacts=[], log_line_count=len(lines),
                  log_tail=lines[-20:])
    if args.continue_cairo:
        report.update(continue_cairo=True, cairo_sha256=CAIRO_SHA256)
    report['completed_probe'] = bool(status == 0 and report['armory_ending'] and report.get('packets')
                                     and report.get('retirements'))
    return write_report(report, args.report_output)


def write_report(report, report_output):
    report['qualification'] = qualification(report)
    report_output.parent.mkdir(parents=True, exist_ok=True)
    report_output.write_text(json.dumps(report, indent=2) + '\n')
    print(f'Wrote Armory audio receipt {report_output}', flush=True)
    return 0 if report['qualification']['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
