#!/usr/bin/env python3
"""Replay the same local commands on serial and isolated native presentation.

Run under tools/run_test.py with --runtime and --report. Every case has a
fixed command, camera and auxiliary RNG schedule. --require-independent
also checks real executor overlap and retained work on the Zanzibar traces.
These instrumented captures are unsuitable for throughput measurements.
"""
import argparse
import csv
import hashlib
import json
import math
import mmap
import os
import re
import tempfile
from contextlib import nullcontext
from dataclasses import asdict, dataclass
from pathlib import Path

from perf_4k60 import parity
from qualify_native_tu15_large_sphere_renderer import command_records
from validate_weapon_runtime_tu15 import private_display


@dataclass(frozen=True)
class Case:
    players: int
    tick: int
    samples: int = 1
    phase: str = '0.5'
    sound: bool = False
    verify: bool = False
    map_name: str = 'zanzibar'
    fire: tuple[int, int] = (0, 0)
    capture_sample: int = 1

    @property
    def displays(self):
        return (self.tick - 2) * self.samples + self.capture_sample

    @property
    def verify_deferred(self):
        return self.phase == '1' and self.players == 1


# phase 1 visits the completed endpoint on the last display of each group.
# By default, capture ends on the first display of the last command. Selected
# cases replay the same command through later displays to compare each image.
CASES = {
    'single': Case(1, 67),
    'effects': Case(1, 67, 2, verify=True),
    'split-single': Case(2, 83),
    'split': Case(2, 83, 4, verify=True),
    'split-last': Case(2, 83, 4, verify=True, capture_sample=4),
    'three': Case(3, 76, 2),
    'four': Case(4, 76, 2),
    'endpoint': Case(1, 95, 3, '1'),
    'endpoint-middle': Case(1, 95, 3, '1', capture_sample=2),
    'endpoint-last': Case(1, 95, 3, '1', capture_sample=3),
    'firing': Case(1, 154, 2, fire=(40, 140)),
    'firing-split': Case(2, 99, 2, '1', fire=(35, 90), sound=True),
    'moving': Case(1, 380),
    'zero': Case(1, 80, 1, '0'),
    'audio': Case(1, 67, 2, sound=True),
    'audio-split': Case(2, 79, 3, sound=True),
    'weather': Case(2, 83, 3, sound=True, verify=True, map_name='backwash'),
    'coagulation': Case(1, 82, 2, map_name='coagulation'),
    # Dune reuses a cluster visit stamp at a shadow query. Highplains
    # starts with more geometry predictions than fit in one drain.
    'cluster-visits': Case(1, 67, 2, map_name='dune', fire=(40, 56), verify=True),
    'geometry-queue': Case(1, 67, 2, map_name='highplains', fire=(40, 56), verify=True),
}
SIZE = (1920, 1080)
STATE = re.compile(r'Local state step=(\d+) tick=(\d+) sha256=([a-f0-9]{64})')
AUDIO = re.compile(r'Local audio frames=(\d+) sha256=([a-f0-9]{64})')
CLOCK = '1797385482'
CONTROL = 'HALO2_REFERENCE_LOCAL_PRESENTATION_WORLD'


def counters(log, label):
    lines = [line for line in log.splitlines() if label in line]
    if len(lines) != 1:
        return {}
    return {key: int(value) for key, value in re.findall(
        r'([a-z0-9_]+)=(\d+)', lines[0].split(label, 1)[1])}


def executor_totals(log, label):
    """A startup view and the match can report on separate executors."""
    totals = {}
    for line in log.splitlines():
        if label not in line:
            continue
        for key, value in counters(line, label).items():
            totals[key] = totals.get(key, 0) + value
    return totals


def dynamic_cpu_comparisons(log):
    marker = 'Dynamic CPU comparison: '
    rows = []
    for line in log.splitlines():
        if marker not in line:
            continue
        prefix, _, digest = line.rpartition(' sha256=')
        rows.append({**counters(prefix, marker), 'sha256': digest})
    return rows


def dynamic_cpu_evidence(control, actual):
    # Eligibility depends on the executing thread's sticky effects and errno.
    # In each process the independent factory sees the exact incoming state.
    # Across processes compare the full request sequence, candidates and output.
    def evidence(run):
        totals = run.get('dynamic_cpu', {})
        if not frame_transfer_checks({'dynamic_cpu': totals}).get('dynamic_cpu', False):
            return None
        rows = run.get('dynamic_cpu_comparisons', [])
        if not rows:
            return None
        trace = []
        for row in rows:
            if (not re.fullmatch(r'[0-9a-f]{64}', row.get('sha256', ''))
                    or not 0 <= row.get('reuses', -1) <= row.get('repeated', -1) <= row.get('calls', -1)
                    or not 0 <= row.get('reused_vertices', -1) <= row.get('repeated_vertices', -1) <= row.get('vertices', -1)
                    or any(not 0 <= row.get(k, -1) <= row['repeated'] - row['reuses']
                           for k in ('sticky', 'status', 'error'))):
                return None
            if row['calls']:
                trace.append(tuple(row[k] for k in ('calls', 'vertices', 'repeated', 'repeated_vertices', 'sha256')))
        if any(sum(row[k] for row in rows) != totals['requests' if k == 'calls' else k]
               for k in ('calls', 'vertices', 'reuses', 'reused_vertices')):
            return None
        return trace

    first, second = evidence(control), evidence(actual)
    return (first is not None and first == second
            and control['dynamic_cpu']['updated_poses'] == control['dynamic_cpu']['updated_vertices'] == 0)


def command_field_counts(log):
    return {key: executor_totals(log, label) for key, label in (
        ('direct', 'Native40E80 command fields: '),
        ('planes', 'Native40E80 plane storage: '),
        ('batches', 'Native40E80 store batches: '),
        ('emits', 'Emit41030 stats: '))}


def command_field_evidence(rows, *, required=False, disabled=False):
    """Cross-check admitted ranges against the original walk and emit totals."""
    if not any(rows.values()):
        return not required and not disabled
    direct, planes = rows.get('direct', {}), rows.get('planes', {})
    batches, emits = rows.get('batches', {}), rows.get('emits', {})
    for row, names in ((direct, ('planes', 'banks', 'transparent')),
                       (planes, ('inspected', 'reused')), (batches, ('packets', 'banks')),
                       (emits, ('native', 'reference', 'residual', 'banks', 'transparent'))):
        if not all(row.get(k, -1) >= 0 for k in names):
            return False
    if required and not all(direct[k] for k in ('planes', 'banks', 'transparent')):
        return False
    if disabled and any(direct.values()):
        return False
    # A bank staged before a second bank refuses stays in the residual count.
    return (direct['planes'] <= planes['reused']
            and direct['transparent'] <= min(batches['packets'], emits['transparent'])
            and direct['banks'] <= emits['banks'] + emits['residual']
            and direct['banks'] + direct['transparent'] <= emits['native'] + emits['residual'])


def frame_transfer_checks(result):
    """Reconcile stack residues with the successful native transfers only."""
    checks = {}
    groups = result.get('marker_groups')
    if groups:
        calls, empty = groups.get('calls', -1), groups.get('empty', -1)
        checks['marker_groups'] = (
            0 <= empty <= calls and 0 <= groups.get('hits', -1) <= calls - empty
            and groups.get('stores', -1) == 2 * calls - empty and groups.get('refused', -1) >= 0)
    emission = result.get('marker_emission')
    if emission:
        calls = emission.get('calls', -1)
        selected, opened = emission.get('selected', -1), emission.get('opened', -1)
        # One transfer can be revalidated multiple times across child calls.
        checks['marker_emission'] = (
            0 <= opened <= selected <= calls
            and emission.get('stores', -1) == 8 * calls + 2 * selected + 4 * opened
            and all(emission.get(k, -1) >= 0 for k in ('refused', 'resumed', 'invalidated')))
    gate = result.get('indexed_gate')
    if gate:
        calls, matches = gate.get('calls', -1), gate.get('matches', -1)
        sites = ('elements', 'views', 'locations', 'basis', 'activity')
        # Every call retained its return address. A match reached both saves.
        checks['indexed_gate'] = (
            0 <= matches <= calls and all(gate.get(k, -1) >= 0 for k in sites)
            and sum(gate[k] for k in sites) == calls
            and calls + 2 * matches <= gate.get('stores', -1) <= 3 * calls
            and all(gate.get(k, -1) >= 0 for k in ('policy', 'inputs', 'writes')))
    pairs = result.get('pair_transforms')
    if pairs:
        relative, collections, normals, types = (
            pairs.get(k, -1) for k in ('relative', 'collections', 'normals', 'types'))
        contacts, scaled = pairs.get('contacts', -1), pairs.get('scaled', -1)
        # Every 128-bit vector is committed as two ordered stores.
        # Scaling from point B leaves one additional distance spill.
        checks['pair_transforms'] = (
            min(relative, collections, normals, types) >= 0 and 0 <= scaled <= contacts
            and pairs.get('stores', -1) == (
                17 * relative + 16 * collections + 6 * normals + types + 12 * contacts + scaled)
            and all(pairs.get(k, -1) >= 0 for k in ('policy', 'inputs', 'writes')))
    attachments = result.get('frame_attachments')
    if attachments:
        reservations = attachments.get('reservations', -1)
        declined = attachments.get('declined', -1)
        caller = attachments.get('caller_stores', -1)
        # The callee can decline a prepared transfer if the storage or
        # observation policy changes after the three caller writes.
        checks['frame_attachments'] = (
            min(reservations, declined) >= 0 and caller % 3 == 0
            and reservations <= caller // 3 <= reservations + declined
            and attachments.get('probes', -1) == 2 * reservations
            and attachments.get('stores', -1) == 4 * reservations)
    lens = result.get('attachment_lens')
    if lens:
        pairs = lens.get('pairs', -1)
        checks['attachment_lens'] = (
            pairs >= 0 and lens.get('declined', -1) >= 0
            and pairs <= lens.get('reads', -1) <= 12 * pairs)
    scalar = result.get('object_scalar')
    if scalar:
        calls = scalar.get('calls', -1)
        sites = ('first', 'second', 'contrails', 'emitters', 'parameters', 'sources')
        routes = ('one', 'zero', 'absent')
        # A missing object skips the second value store. World::frame
        # already wrote four caller words for each emitter root.
        checks['object_scalar'] = (
            all(scalar.get(k, -1) >= 0 for k in (*sites, *routes, 'policy', 'inputs', 'writes', 'cached', 'authored'))
            and calls == sum(scalar[k] for k in sites) == sum(scalar[k] for k in routes)
            and scalar.get('stores', -1) == 12 * calls - 4 * scalar['emitters'] - scalar['absent'])
    light = result.get('light_scalar')
    if light:
        checks['light_scalar'] = (
            0 <= light.get('active', -1) <= light.get('calls', -1)
            and all(light.get(k, -1) >= 0 for k in ('policy', 'arguments', 'writes', 'faults')))
    fields = result.get('effect_event_fields')
    if fields:
        checks['effect_event_fields'] = (
            fields.get('calls', -1) >= 0 and fields.get('refused', -1) >= 0
            and 0 <= fields.get('stack_reads', -1) <= fields.get('reads', -1)
            and 0 <= fields.get('groups', -1) <= fields['reads']
            and 0 <= fields.get('policy', -1) <= fields['refused']
            and 0 <= fields.get('separate', -1) <= fields['reads']
            and fields.get('ordered', -1) >= fields['policy']
            and fields['separate'] + fields['ordered'] >= fields['refused']
            and fields['groups'] + fields['separate'] <= fields['reads']
            and bool(fields['reads']) == bool(fields['groups'] + fields['separate'])
            and (fields['calls'] > 0 or fields['groups'] + fields['refused'] == 0))
    scans = result.get('resource_scans')
    if scans:
        calls, empty = scans.get('calls', -1), scans.get('empty', -1)
        queries, rows = scans.get('queries', -1), scans.get('rows', -1)
        # A nonempty scan also saves EDI. Each real query writes its return
        # address, saved ESI and the zero fence in the resource.
        checks['resource_scans'] = (
            0 <= empty <= calls and 0 <= queries <= rows <= 16 * (calls - empty)
            and rows >= calls - empty and scans.get('stores', -1) == 5 * calls - empty + 3 * queries
            and all(scans.get(k, -1) >= 0 for k in ('policy', 'inputs', 'capacity', 'fences', 'writes'))
            and ('resource_query' not in result or queries <= result['resource_query'].get('direct', 0)))
    for name, first, second in (('light_reconnect', 'tick', 'placement'),
                                ('node_rebuild', 'placement', 'motion')):
        transfer = result.get(name)
        if transfer:
            calls = transfer.get('calls', -1)
            checks[name] = (
                all(transfer.get(k, -1) >= 0 for k in (first, second, 'declined', 'faults'))
                and calls == transfer[first] + transfer[second]
                and transfer.get('stores', -1) == 2 * (calls + transfer['faults']))
    basis = result.get('effect_basis_fields')
    if basis:
        accepted = basis.get('accepted', -1)
        checks['effect_basis_fields'] = (
            0 <= accepted <= basis.get('calls', -1)
            and 0 <= basis.get('stack_reads', -1) <= min(2 * accepted, basis.get('reads', -1))
            and basis.get('fallback_reads', -1) >= 0
            and basis['reads'] + basis['fallback_reads'] == 24 * accepted
            and basis.get('stores', -1) == 9 * accepted)
    simplex = result.get('pair_simplex')
    if simplex:
        checks['pair_simplex'] = (
            all(simplex.get(k, -1) >= 0 for k in ('calls', 'faults', 'policy', 'inputs'))
            and simplex.get('stores', -1) == 8 * (simplex['calls'] + simplex['faults']))
    location = result.get('effect_location_fields')
    if location:
        accepted = location.get('accepted', -1)
        checks['effect_location_fields'] = (
            0 <= location.get('copies', -1) <= accepted <= location.get('calls', -1)
            and location.get('reads', -1) >= 0 and location.get('fallback_reads', -1) >= 0
            and location['reads'] + location['fallback_reads'] == 18 * accepted
            and location.get('stores', -1) == 13 * location['copies'])
    sound = result.get('object_sound')
    if sound:
        channel, relation = sound.get('channel', -1), sound.get('relation', -1)
        checks['object_sound'] = (
            channel >= 0 and relation >= 0 and sound.get('calls', -1) == channel + relation
            and 0 <= sound.get('faults', -1) <= sound['calls'] and sound.get('declined', -1) >= 0
            and sound.get('stores', -1) == 2 * channel + 5 * relation
            and 0 <= sound.get('inputs', -1) <= channel + 2 * relation)
    collection = result.get('collection_arguments')
    if collection:
        filters, shapes, queries = (collection.get(k, -1) for k in ('filters', 'shapes', 'queries'))
        checks['collection_arguments'] = (
            min(filters, shapes, queries) >= 0
            and collection.get('stores', -1) == 12 * filters + 5 * shapes + 7 * queries
            and 0 <= collection.get('faults', -1) <= filters + shapes + queries
            and all(collection.get(k, -1) >= 0 for k in ('policy', 'inputs', 'target', 'refused')))
    marker = result.get('object_marker')
    if marker:
        calls, faults = marker.get('calls', -1), marker.get('faults', -1)
        checks['object_marker'] = (
            0 <= faults <= calls and calls - faults <= marker.get('inputs', -1) <= calls
            and marker.get('stores', -1) == 4 * calls and marker.get('declined', -1) >= 0)
    position = result.get('motion_position')
    if position:
        direct, declined = position.get('direct', -1), position.get('declined', -1)
        checks['motion_position'] = (
            declined >= 0 and position.get('calls', -1) == direct + declined
            and 0 <= position.get('presented', -1) <= direct and 0 <= position.get('faults', -1) <= direct)
    island = result.get('body_island')
    if island:
        transform, tick = island.get('transform', -1), island.get('tick', -1)
        declined = island.get('declined', -1)
        checks['body_island'] = (
            transform >= 0 and tick >= 0 and island.get('calls', -1) == transform + tick + declined
            and 0 <= island.get('presented', -1) <= transform + tick
            and 0 <= island.get('faults', -1) <= declined)
    snapshot = result.get('body_snapshot')
    if snapshot:
        moving, fixed = snapshot.get('moving', -1), snapshot.get('fixed', -1)
        reasons = [snapshot.get(k, -1) for k in ('policy', 'composed', 'inputs', 'alias', 'outputs')]
        checks['body_snapshot'] = (
            min(moving, fixed, *reasons) >= 0 and snapshot.get('calls', -1) == moving + fixed + sum(reasons)
            and snapshot.get('stores', -1) == 25 * moving + 21 * fixed)
    rotation = result.get('body_rotation')
    if rotation:
        positive, diagonal = rotation.get('positive', -1), rotation.get('diagonal', -1)
        reasons = [rotation.get(k, -1) for k in ('policy', 'inputs', 'outputs')]
        checks['body_rotation'] = (
            min(positive, diagonal, *reasons) >= 0 and rotation.get('calls', -1) == positive + diagonal + sum(reasons)
            and rotation.get('stores', -1) == 7 * positive + 14 * diagonal)
    for key in ('phantom_velocity', 'phantom_channels', 'component_frame'):
        update = result.get(key)
        if not update:
            continue
        direct = update.get('direct', -1)
        reasons = [update.get(k, -1) for k in ('policy', 'inputs', 'writes')]
        valid = min(direct, *reasons) >= 0 and update.get('calls', -1) == direct + sum(reasons)
        if key == 'phantom_channels':
            linear, angular = update.get('linear', -1), update.get('angular', -1)
            checks[key] = (valid and min(linear, angular) >= 0 and linear + angular == direct
                           and 0 <= update.get('defaults', -1) <= direct and update.get('stores', -1) == 4 * direct)
        elif key == 'phantom_velocity':
            linear, angular = update.get('linear', -1), update.get('angular', -1)
            checks[key] = (valid and 0 <= update.get('notify', -1) <= update['inputs']
                           and 0 <= linear <= direct and 0 <= angular <= direct
                           and update.get('stores', -1) == 4 * direct + 4 * linear + 3 * angular)
        else:
            parent = update.get('parent', -1)
            single, multiple = update.get('single', -1), update.get('multiple', -1)
            checks[key] = (valid and min(single, multiple) >= 0 and single + multiple == direct
                           and 0 <= update.get('presented', -1) <= direct
                           and 0 <= parent <= direct
                           and update.get('stores', -1) == 26 * single + 25 * multiple + 11 * parent)
    direction = result.get('particle_direction')
    if direction:
        animation, rotation, scaled = (direction.get(k, -1) for k in ('animation', 'rotation', 'scaled'))
        reasons = [direction.get(k, -1) for k in ('policy', 'inputs', 'outputs')]
        direct = animation + rotation
        checks['particle_direction'] = (
            min(animation, rotation, *reasons) >= 0 and 0 <= scaled <= direct
            and direction.get('calls', -1) == direct + sum(reasons)
            and direction.get('stores', -1) == 3 * (direct + scaled))
    component = result.get('component_island')
    if component:
        direct, tick, cluster = (component.get(k, -1) for k in ('direct', 'tick', 'cluster'))
        empty, active, rows = (component.get(k, -1) for k in ('empty', 'active', 'rows'))
        reasons = [component.get(k, -1) for k in ('policy', 'inputs', 'writes')]
        checks['component_island'] = (
            min(tick, cluster, *reasons) >= 0 and direct == tick + cluster
            and component.get('calls', -1) == direct + sum(reasons)
            and 0 <= empty <= direct and 0 <= active <= direct - empty <= rows
            and component.get('stores', -1) == 6 * tick + 7 * cluster - empty + 3 * rows)
    surface = result.get('surface_polygons')
    if surface:
        structures, instances, raw = (surface.get(k, -1) for k in ('structures', 'instances', 'raw'))
        valid = (min(structures, instances, raw) >= 0
                 and all(surface.get(k, -1) >= 0 for k in ('policy', 'inputs', 'guarded'))
                 and surface.get('stores', -1) == 4 * structures + 7 * instances)
        if 'collection_polygon' in result:
            # A raw packet can be copied before a ring fails. It does not
            # necessarily imply that the polygon was accepted.
            polygon = result['collection_polygon']
            calls, invalid, guarded = (polygon.get(k, -1) for k in ('calls', 'invalid', 'guarded'))
            typed = structures + instances
            valid = (valid and min(invalid, guarded) >= 0
                     and typed <= calls <= typed + raw <= calls + invalid + guarded)
        checks['surface_polygons'] = valid
    sections = result.get('section_writes')
    if sections:
        plans = sections.get('hits', -1) + sections.get('builds', -1)
        requests = sections.get('requests', -1)
        windows, linked, stores = (sections.get(k, -1) for k in ('windows', 'window_requests', 'window_stores'))
        # A selected region always writes its choice. Each linked request
        # also writes an age and an active permutation. Unlinked regions
        # only write their choice. A plan has at most sixteen regions.
        checks['section_writes'] = (
            min(sections.get(k, -1) for k in ('hits', 'builds', 'refused')) >= 0
            and 0 <= sections.get('new_frames', -1) <= sections['hits']
            and 0 <= windows <= plans and 0 <= linked <= requests <= 16 * plans
            and max(windows, linked) <= stores - 2 * linked <= 16 * windows)
    defaults = result.get('submission_defaults')
    if defaults:
        checks['submission_defaults'] = all(defaults.get(k, -1) >= 0 for k in ('grouped', 'scalar'))
    surfaces = result.get('surface_filters')
    if surfaces:
        batches = surfaces.get('batches', -1)
        keys = surfaces.get('keys', -1)
        tested = surfaces.get('checked', -1)
        reused = surfaces.get('reuses', -1)
        refused = [surfaces.get(k, -1) for k in ('policy', 'inputs', 'writes')]
        # Every batch checks at least two keys. An unconditional key can
        # bypass a surface lookup. All BSP keys share one table per batch.
        checks['surface_filters'] = (
            min(batches, *refused) >= 0 and surfaces.get('calls') == batches + sum(refused)
            and keys >= 2 * batches and bool(keys) == bool(batches)
            and 0 <= reused <= tested <= keys and tested - reused <= batches
            and (not tested or tested > reused) and surfaces.get('stores') == 3 * keys)
    programs = result.get('mopp_programs')
    if programs:
        direct = programs.get('direct', -1)
        refused = [programs.get(key, -1) for key in ('policy', 'inputs', 'writes')]
        checks['mopp_programs'] = (
            min(direct, *refused) >= 0 and programs.get('calls') == direct + sum(refused)
            and programs.get('stores') == 14 * direct and programs.get('faults') == 0)
    ray = result.get('mopp_ray_arguments')
    if ray:
        # A throw before the child returns counts as a fault and never as
        # a successful shape or collector. A changed argument is reloaded.
        checks['mopp_ray_arguments'] = (
            0 <= ray.get('reloaded', -1) <= ray.get('collectors', -1)
            and all(ray.get(k, -1) >= 0 for k in ('shapes', 'policy', 'inputs', 'target', 'refused', 'faults')))
    sweep = result.get('bound_sweep')
    if sweep:
        direct = sweep.get('direct', -1)
        checks['bound_sweep'] = (
            min(direct, sweep.get('declined', -1), sweep.get('growth', -1)) >= 0
            and sweep.get('calls', -1) == direct + sweep['declined'] and sweep.get('faults') == 0
            and sweep.get('stores') == 6 * direct and sweep.get('arguments') == 4 * direct
            and sweep.get('locals') == 2 * direct and sweep.get('lanes') == 10 * direct)
    reserve = result.get('bound_reserve')
    if reserve:
        direct = reserve.get('direct', -1)
        checks['bound_reserve'] = (
            all(reserve.get(k, -1) >= 0 for k in ('direct', 'declined', 'first', 'second'))
            and reserve.get('calls') == direct + reserve['declined']
            and reserve['first'] + reserve['second'] == reserve.get('arguments') == direct
            and reserve.get('fields') == 4 * direct
            and reserve.get('stores') == 23 * reserve['first'] + 24 * reserve['second']
            and 0 <= reserve.get('allocator', -1) <= reserve['declined'])
    release = result.get('bound_release')
    if release:
        direct = release.get('direct', -1)
        checks['bound_release'] = (
            all(release.get(k, -1) >= 0 for k in ('first', 'second', 'declined', 'direct'))
            and release.get('calls') == direct + release['declined']
            and release['first'] + release['second'] == direct
            and release.get('fields') == 3 * direct and release.get('stores') == 14 * direct
            and 0 <= release.get('allocator', -1) <= release['declined'])
    compose = result.get('bound_compose')
    if compose:
        direct = compose.get('direct', -1)
        checks['bound_compose'] = (
            min(direct, compose.get('declined', -1)) >= 0
            and compose.get('calls') == direct + compose['declined']
            and compose.get('arguments') == 2 * direct and compose.get('vectors') == 20 * direct
            and compose.get('stores') == 23 * direct)
    fixed = result.get('fixed_queries')
    if fixed:
        kinds = ('clamp', 'acceleration', 'kind', 'lights', 'motion', 'particle')
        checks['fixed_queries'] = (
            all(fixed.get(k, -1) >= 0 for k in ('direct', 'policy', 'inputs', *kinds))
            and fixed.get('calls') == fixed['direct'] + fixed['policy'] + fixed['inputs']
            and fixed['direct'] == sum(fixed[k] for k in kinds))
    material = result.get('contact_material')
    if material:
        kinds = ('instance', 'global', 'defaults', 'stopped')
        checks['contact_material'] = (
            all(material.get(k, -1) >= 0 for k in ('direct', 'policy', 'inputs', *kinds))
            and material.get('calls') == material['direct'] + material['policy'] + material['inputs']
            and material['direct'] == sum(material[k] for k in kinds))
    plan = result.get('lens_plan')
    if plan:
        shapes = ('normal', 'special', 'pair')
        checks['lens_plan'] = (
            all(plan.get(k, -1) >= 0 for k in (*shapes, 'checked'))
            and plan.get('direct') == sum(plan[k] for k in shapes)
            and plan.get('calls') == plan['direct'] + plan['checked']
            and plan.get('inputs') == 6 * plan['direct'])
    for section in ('fade_model', 'fade_shadow'):
        fade = result.get(section)
        if fade:
            direct = fade.get('direct', -1)
            checks[section] = (
                direct >= 0 and fade.get('declined', -1) >= 0
                and fade.get('calls') == direct + fade['declined']
                and fade.get('conversions') == 2 * direct
                and 12 * direct <= fade.get('stores', -1) <= 14 * direct)
    masks = result.get('motion_sensor_masks')
    if masks:
        fields = ('visible', 'direct', 'single', 'quarters', 'fallback', 'pixels')
        checks['motion_sensor_masks'] = (
            all(masks.get(k, -1) >= 0 for k in fields)
            and masks['visible'] == masks['direct'] + masks['fallback']
            and masks['direct'] == masks['single'] + masks['quarters']
            and 4096 * masks['direct'] <= masks['pixels'] <= 262144 * masks['direct']
            and masks['pixels'] % 4096 == 0)
    walk = result.get('player_walk')
    if walk:
        keys = ('direct', 'linked', 'active', 'matched', 'skipped', 'scans', 'saved', 'stores', 'declined')
        checks['player_walk'] = (
            all(walk.get(k, -1) >= 0 for k in keys)
            and walk['linked'] + walk['active'] == walk['direct']
            and walk['matched'] <= walk['saved'] <= walk['scans'] <= walk['direct']
            and walk['skipped'] <= 16 * walk['saved']
            and walk['stores'] == 8 * walk['direct'] + 2 * walk['scans'] + walk['saved'] + 3 * walk['skipped'])
    vectors = result.get('motion_vectors')
    channels = result.get('channel_positions')
    if channels:
        positions = channels.get('positions', -1)
        clamps = channels.get('clamps', -1)
        direct = positions + clamps
        faults = channels.get('faults', -1)
        requests = channels.get('requests', -1)
        declines = [channels.get(k, -1) for k in ('policy', 'inputs', 'descriptor', 'writes')]
        sites = result.get('descriptor_typed_returns', {})
        # Every admitted position serves three descriptor requests. A clamp
        # alone serves two. A stopped call still serves its first request.
        possible = 3 * positions + 2 * clamps
        checks['channel_positions'] = (
            min(positions, clamps, *declines) >= 0 and 0 <= faults <= direct
            and channels.get('calls') == direct + sum(declines)
            and max(direct, possible - 2 * faults) <= requests <= possible
            and channels.get('reuses') == requests - direct
            and sites.get('pc_1ce8f6', 0) >= positions
            and sites.get('pc_1ce839', 0) >= max(clamps, direct - faults)
            and sites.get('pc_1cec91', 0) >= direct - faults
            and channels.get('stores', -1) >= 4 * requests + 9 * (direct - faults)
                + 2 * max(positions - faults, 0))
    acceleration = result.get('frame_acceleration')
    if acceleration:
        outcomes = ('direct', 'policy', 'inputs', 'target', 'writes')
        checks['frame_acceleration'] = (
            all(acceleration.get(k, -1) >= 0 for k in outcomes)
            and acceleration.get('calls') == sum(acceleration[k] for k in outcomes)
            and acceleration.get('stores') == 21 * acceleration['direct']
            and acceleration['direct'] <= (vectors or {}).get('object_linear', 0))
    if vectors:
        kinds = ('place_linear', 'place_angular', 'object_linear', 'object_angular')
        outcomes = ('direct', 'policy', 'target', 'source', 'refused')
        checks['motion_vectors'] = (
            all(vectors.get(k, -1) >= 0 for k in (*kinds, *outcomes))
            and vectors.get('calls') == sum(vectors[k] for k in outcomes)
            and vectors['direct'] == vectors.get('inputs') == sum(vectors[k] for k in kinds)
            and vectors.get('stores') == 4 * vectors['direct'])
        outcomes = ('center_direct', 'center_policy', 'center_source', 'center_refused')
        checks['motion_center'] = (
            all(vectors.get(k, -1) >= 0 for k in outcomes)
            and vectors.get('center_calls') == sum(vectors[k] for k in outcomes)
            and vectors.get('center_inputs') == 2 * vectors['center_direct']
            and vectors.get('center_stores') == 15 * vectors['center_direct'])
        outcomes = ('angle_direct', 'angle_policy', 'angle_source', 'angle_refused')
        checks['motion_angle'] = (
            all(vectors.get(k, -1) >= 0 for k in outcomes)
            and vectors.get('angle_calls') == sum(vectors[k] for k in outcomes)
            and vectors.get('angle_stores') == 6 * vectors['angle_direct'])
    detach = result.get('item_detach')
    if detach:
        kinds = ('detached', 'empty', 'absent')
        checks['item_detach'] = (
            all(detach.get(k, -1) >= 0 for k in ('direct', 'members', 'secondary', 'refused', *kinds))
            and detach.get('calls') == detach['direct'] + detach['members'] + detach['secondary'] + detach['refused']
            and detach['direct'] == sum(detach[k] for k in kinds)
            and detach.get('stores') == detach['detached'] + 5 * detach['empty'] + 6 * detach['absent'])
    damage_object = result.get('damage_object')
    if damage_object:
        checks['damage_object'] = (
            all(damage_object.get(k, -1) >= 0 for k in ('direct', 'declined', 'posted', 'missed'))
            and damage_object.get('calls') == damage_object['posted'] + damage_object['declined']
            and damage_object['posted'] == damage_object['direct'] + damage_object['missed']
            and damage_object.get('inputs') == damage_object['direct']
            and damage_object.get('stores') == 5 * damage_object['direct'])
    wake = result.get('wake_tree')
    if wake:
        checks['wake_tree'] = (
            all(wake.get(k, -1) >= 0 for k in ('direct', 'policy', 'inputs', 'faults', 'component', 'pose'))
            and wake.get('calls') == wake['direct'] + wake['policy'] + wake['inputs'] + wake['faults']
            and wake['direct'] == wake['component'] + wake['pose'])
    root_ray = result.get('particle_root')
    if root_ray:
        checks['particle_root'] = (
            all(root_ray.get(k, -1) >= 0 for k in ('published', 'direct', 'refused', 'resumed', 'faults'))
            and root_ray.get('calls') == root_ray['published'] + root_ray['refused']
            and root_ray['published'] == root_ray['direct'] + root_ray['resumed'] + root_ray['faults']
            and root_ray.get('arguments') == 6 * root_ray['direct']
            and root_ray.get('stores') == 7 * root_ray['published'])
    rows = result.get('function_rows')
    if rows:
        checks['function_rows'] = (
            min(rows.get('indexed', -1), rows.get('scanned', -1)) >= 0
            and rows.get('calls') == rows['indexed'] + rows['scanned'])
    literals = result.get('function_literals')
    if literals:
        checks['function_literals'] = (
            min(literals.get('forwarded', -1), literals.get('remapped', -1)) >= 0
            and literals.get('calls') == literals['forwarded'] + literals['remapped']
            and 0 <= literals.get('changed', -1) <= literals.get('mcc', -1) <= literals['calls'])
    light = result.get('light_model')
    if light:
        checks['light_model'] = (
            all(light.get(k, -1) >= 0 for k in ('direct', 'parented', 'policy', 'inputs', 'writes'))
            and light.get('calls') == light['direct'] + light['policy'] + light['inputs'] + light['writes']
            and light['parented'] <= light['direct']
            and light.get('stores') == 39 * light['direct'] + 11 * light['parented'])
    shape_types = result.get('moving_shape_types')
    if shape_types:
        kinds = ('first', 'second', 'refresh')
        checks['moving_shape_types'] = (
            all(shape_types.get(k, -1) >= 0 for k in ('direct', 'policy', 'inputs', *kinds))
            and shape_types.get('calls') == shape_types['direct'] + shape_types['policy'] + shape_types['inputs']
            and shape_types['direct'] == sum(shape_types[k] for k in kinds))
    camera_inputs = result.get('first_person_camera_inputs')
    if camera_inputs:
        kinds = ('basis', 'inverse', 'policy', 'inputs', 'writes')
        checks['first_person_camera_inputs'] = (
            all(camera_inputs.get(k, -1) >= 0 for k in kinds)
            and camera_inputs.get('calls') == sum(camera_inputs[k] for k in kinds)
            and 0 <= camera_inputs.get('cleared', -1) <= camera_inputs['inverse']
            and camera_inputs.get('stores') == 20 * camera_inputs['basis'] + 15 * camera_inputs['inverse'])
    remainder = result.get('curve_remainder')
    if remainder:
        direct = remainder.get('periodic', -1) + remainder.get('transition', -1) + remainder.get('wheel', -1)
        kinds = ('periodic', 'transition', 'wheel', 'policy', 'inputs', 'writes')
        checks['curve_remainder'] = (
            all(remainder.get(k, -1) >= 0 for k in kinds)
            and remainder.get('calls') == sum(remainder[k] for k in kinds)
            and 0 <= remainder.get('zero', -1) <= direct
            and remainder.get('stores') == 12 * direct + 9 * remainder['wheel'])
    attachment_inputs = result.get('first_person_attachment_inputs')
    if attachment_inputs:
        kinds = ('managers', 'weights', 'policy', 'inputs', 'writes', 'curves')
        checks['first_person_attachment_inputs'] = (
            all(attachment_inputs.get(k, -1) >= 0 for k in kinds)
            and attachment_inputs.get('calls') == sum(attachment_inputs[k] for k in kinds)
            and 0 <= attachment_inputs.get('nested', -1) <= attachment_inputs['weights']
            and attachment_inputs.get('stores') == attachment_inputs['managers'] + attachment_inputs['weights']
                + attachment_inputs['nested'])
    local_types = result.get('local_shape_types')
    if local_types:
        kinds = ('collection', 'swept', 'cache')
        checks['local_shape_types'] = (
            all(local_types.get(k, -1) >= 0 for k in ('direct', 'policy', 'inputs', 'other',
                                                       'type_23', 'type_24', *kinds))
            and local_types.get('calls') == (local_types['direct'] + local_types['policy']
                                             + local_types['inputs'] + local_types['other'])
            and local_types['direct'] == sum(local_types[k] for k in kinds)
            and local_types['direct'] == local_types['type_23'] + local_types['type_24'])
    scale = result.get('attachment_scale')
    if scale:
        checks['attachment_scale'] = (
            0 <= scale.get('named', -1) <= scale.get('calls', -1)
            and 0 <= scale.get('faults', -1) <= scale['calls']
            and scale.get('declined', -1) >= 0)
    vector = result.get('effect_vector')
    if vector:
        checks['effect_vector'] = (
            min(vector.get('direct', -1), vector.get('declined', -1)) >= 0
            and vector.get('calls') == vector['direct'] + vector['declined'])
    datum = result.get('effect_datum_calls')
    if datum:
        groups = ('particles', 'emitters', 'parts', 'elements', 'locations')
        checks['effect_datum_calls'] = (
            all(datum.get(k, -1) >= 0 for k in ('direct', 'policy', 'stack', *groups))
            and datum.get('calls') == datum['direct'] + datum['policy'] + datum['stack']
            and datum['direct'] == sum(datum[k] for k in groups)
            and 0 <= datum.get('stopped', -1) <= datum['direct'])
    instance = result.get('instance_query')
    if instance:
        categories = ('direct', 'policy', 'inputs', 'target', 'writes', 'faults', 'guards')
        completed = instance.get('direct', 0) + instance.get('faults', 0)
        checks['instance_query'] = (
            all(instance.get(k, -1) >= 0 for k in categories)
            and instance.get('calls') == sum(instance[k] for k in categories)
            and 0 <= instance.get('collection', -1) <= completed
            and 0 <= instance.get('late', -1) <= completed
            and 0 <= instance.get('arguments', -1) <= 9 * completed
            and (instance['late'] > 0 or instance['faults'] > 0
                 or instance['arguments'] == 9 * instance['direct']))
    integer = result.get('integer_queries')
    if integer:
        kinds = ('cluster', 'hierarchy', 'slot', 'kind', 'both', 'channel', 'hold')
        checks['integer_queries'] = (
            all(integer.get(k, -1) >= 0 for k in ('direct', 'policy', 'inputs', *kinds))
            and integer.get('calls') == integer['direct'] + integer['policy'] + integer['inputs']
            and integer['direct'] == sum(integer[k] for k in kinds)
            and 0 <= integer.get('stopped', -1) <= integer['direct'])
    matrix = result.get('body_matrix')
    if matrix:
        declined = ('policy', 'inputs', 'offset', 'writes')
        checks['body_matrix'] = (
            all(matrix.get(k, -1) >= 0 for k in ('direct', 'marker', 'row', *declined))
            and matrix.get('calls') == matrix['direct'] + sum(matrix[k] for k in declined)
            and matrix['direct'] == matrix['marker'] + matrix['row']
            and 0 <= matrix.get('presented', -1) <= matrix['direct']
            and matrix.get('stores') == 22 * matrix['direct'])
    runs = result.get('shadow_object_runs')
    if runs:
        # Independent validation has an active visibility observer.
        checks['shadow_object_runs'] = runs == {'windows': 0, 'reused': 0, 'uses': 0}
    locations = result.get('presented_locations')
    if locations:
        checks['presented_locations'] = (
            all(locations.get(k, -1) >= 0 for k in ('inactive', 'stale', 'reused'))
            and locations.get('checks') == locations['inactive'] + locations['reused'] + locations['stale']
            and 0 <= locations.get('secondary', -1) <= locations['checks']
            and locations['reused'] <= locations.get('walks_saved', -1) <= locations['reused']
                + min(locations['secondary'], locations['reused']))
    disks = result.get('placement_disks')
    if disks:
        direct, vertices = disks.get('direct', -1), disks.get('vertices', -1)
        checks['placement_disks'] = (0 <= disks.get('exceptional', -1) <= direct <= vertices <= 128 * direct
                                     and disks.get('fallback', -1) >= 0)
    deferred = result.get('deferred_chains')
    if deferred:
        direct, nodes = deferred.get('direct', -1), deferred.get('nodes', -1)
        claimed, selected = deferred.get('claimed', -1), deferred.get('claimed_nodes', -1)
        declined = ('disabled', 'ranges', 'math', 'refused')
        checks['deferred_chains'] = (
            0 <= direct <= nodes <= 77 * direct and deferred.get('stores') == 20 * nodes
            and 0 <= claimed <= direct and claimed <= selected <= min(nodes, 77 * claimed)
            and direct - claimed <= nodes - selected <= 77 * (direct - claimed)
            and all(deferred.get(k, -1) >= 0 for k in declined)
            and deferred.get('attempts') == direct + sum(deferred[k] for k in declined))
    body = result.get('frame_body_queries')
    if body:
        groups = ('seats', 'vehicles', 'weapons', 'placements', 'effects')
        declines = ('policy', 'inputs', 'writes')
        checks['frame_body_queries'] = (
            all(body.get(k, -1) >= 0 for k in (*groups, *declines))
            and body.get('direct') == sum(body[k] for k in groups)
            and body.get('calls') == body['direct'] + sum(body[k] for k in declines)
            and 0 <= body.get('hits', -1) <= body.get('masks', -1) <= body['direct']
            and body.get('stores') == 2 * body['direct'])
    inverse = result.get('frame_inverses')
    if inverse:
        direct = inverse.get('direct', -1)
        paths = [inverse.get(k, -1) for k in ('components', 'targets', 'nodes')]
        declined = [inverse.get(k, -1) for k in ('policy', 'inputs', 'writes')]
        checks['frame_inverses'] = (
            min(*paths, *declined) >= 0 and sum(paths) == direct
            and inverse.get('calls', -1) == direct + sum(declined)
            and 0 <= inverse.get('presented', -1) <= paths[0]
            and 0 <= inverse.get('cleared', -1) <= direct and inverse.get('stores', -1) == 15 * direct)
    typed = result.get('type_objects')
    if typed:
        posted = typed.get('posted', -1)
        checks['type_objects'] = (
            all(typed.get(k, -1) >= 0 for k in ('machines', 'deaths', 'devices', 'declined', 'missed'))
            and 0 <= posted == typed.get('calls', -1) - typed['declined']
            and posted == typed['machines'] + typed['deaths'] + typed['devices'] + typed['missed']
            and posted - typed['missed'] <= typed.get('routed', -1) <= posted
            and typed.get('stores') == 2 * posted)
    updates = result.get('update_calls')
    if updates:
        direct = updates.get('direct', -1)
        routes = {
            'machines': ('10dd5b', '1179c0', 'callback'),
            'devices': ('10dd5b', '10b840', 'callback'),
            'deaths': ('10dd5b', '1030f0', 'callback'),
            'damage': ('be557', 'd8330', 'routed'),
        }
        paths = [updates.get(k, -1) for k in routes]
        calls = updates.get('calls', -1)
        # Count service entries independently of the selected child. A declined
        # entry can still make the same callback via the general dispatcher.
        if 'services' in result:
            services = result['services']
            checks['update_services'] = all(
                0 <= updates.get(kind, -1) <= sum(row['calls'] for row in services
                    if (row['site'], row['target'], row['route']) == route)
                for kind, route in routes.items())
        checks['update_calls'] = (
            min(*paths, updates.get('declined', -1)) >= 0 and sum(paths) == direct
            and calls == direct + updates['declined'] and 0 <= updates.get('stopped', -1) <= direct
            and (not typed or not damage_object or
                 calls == typed.get('posted', -1) + damage_object.get('posted', -1)))
    wheel = result.get('wheel_contacts')
    if wheel:
        admitted = wheel.get('first', -1) + wheel.get('second', -1)
        checks['wheel_contacts'] = (
            all(wheel.get(k, -1) >= 0 for k in ('first', 'second', 'policy', 'refused'))
            and wheel.get('calls') == admitted + wheel['policy'] + wheel['refused']
            and 0 <= wheel.get('missing', -1) <= wheel.get('empty', -1) <= admitted
            and 0 <= wheel.get('faults', -1) <= admitted
            and 0 <= wheel.get('restored', -1) <= admitted - wheel['faults']
            and 0 <= wheel.get('members', -1) <= admitted - wheel['empty']
            and wheel.get('stores') == 10 * admitted + 8 * wheel['empty'] + 10 * wheel['members']
            and wheel.get('inputs') == 2 * admitted
            and all(wheel.get(k, -1) >= 0 for k in ('children', 'candidates', 'visits', 'skipped', 'declines',
                                                     'lists', 'selected'))
            and wheel['candidates'] <= wheel['children'] <= admitted
            and wheel['skipped'] <= wheel['visits'] <= wheel['candidates']
            and max(wheel['lists'], wheel['selected']) <= wheel['declines'] <= wheel['candidates']
            and wheel.get('child_inputs') == 2 * wheel['visits'] + wheel['declines']
            and wheel.get('child_stores') == (7 * (wheel['visits'] + wheel['declines']) - 2 * wheel['skipped']
                                              + wheel['lists'] + wheel['selected']))
        if any(k.startswith('distance_') for k in wheel):
            direct = wheel.get('distance_direct', -1)
            checks['wheel_distance'] = (
                0 <= direct <= wheel.get('distance_calls', -1) <= admitted
                and 0 <= wheel.get('distance_rows', -1) <= 32 * direct
                and wheel.get('distance_stores') == 5 * direct)
    key = result.get('contact_key')
    if key:
        direct = key.get('direct', -1)
        checks['contact_key'] = (
            all(key.get(k, -1) >= 0 for k in ('policy', 'inputs', 'writes', 'indexed', 'pairs'))
            and 0 <= key.get('matches', -1) <= direct and key['indexed'] + key['pairs'] <= direct
            and key.get('calls') == direct + key['policy'] + key['inputs'] + key['writes']
            and 0 <= key.get('moving_direct', -1) <= key.get('moving_calls', -1) <= key['calls']
            and key['moving_direct'] <= direct
            and key['moving_calls'] - key['moving_direct'] <= key['policy'] + key['inputs'] + key['writes']
            and key.get('arguments') == 11 * direct + 4 * key['pairs']
            and key.get('stores') == 18 * direct + 6 * key['pairs'])
    audio_scalar = result.get('audio_scalar')
    if audio_scalar:
        direct = audio_scalar.get('direct', -1)
        checks['audio_scalar'] = (
            all(audio_scalar.get(k, -1) >= 0 for k in ('sources', 'parameters', 'returns', 'faults', 'declined'))
            and 0 <= direct == audio_scalar.get('calls', -1) - audio_scalar['declined']
            and direct == audio_scalar['sources'] + audio_scalar['parameters']
            and direct == audio_scalar['returns'] + audio_scalar['faults']
            and audio_scalar.get('inputs') == 3 * direct and audio_scalar.get('stores') == 11 * direct
            and (not scalar or audio_scalar['calls'] <= scalar.get('authored', -1)))
    ray = result.get('query_ray')
    if ray:
        direct = ray.get('direct', -1)
        checks['query_ray'] = (
            all(ray.get(k, -1) >= 0 for k in ('declined', 'positive', 'negative', 'finished', 'interrupted',
                                             'features', 'origins', 'directions', 'outputs'))
            and 0 <= direct == ray.get('calls', -1) - ray['declined']
            and direct == ray['positive'] + ray['negative'] == ray['finished'] + ray['interrupted']
            and ray['finished'] <= ray['outputs'] <= direct)
    audio_distance = result.get('audio_distance')
    if audio_distance:
        direct = audio_distance.get('direct', -1)
        declined = ('policy', 'inputs', 'writes')
        checks['audio_distance'] = (
            direct >= 0 and all(audio_distance.get(k, -1) >= 0 for k in
                                ('pan', 'gain', 'background', 'inside', 'outside', *declined))
            and audio_distance.get('calls') == direct + sum(audio_distance[k] for k in declined)
            and direct == audio_distance['pan'] + audio_distance['gain'] + audio_distance['background']
            and direct == audio_distance['inside'] + audio_distance['outside']
            and audio_distance.get('stores') == 6 * direct)
    audio_root = result.get('audio_root')
    if audio_root:
        locations = audio_root.get('locations', -1)
        checks['audio_root'] = (
            0 <= locations <= audio_root.get('direct', -1) and audio_root.get('active') == locations
            and 0 <= audio_root.get('chained', -1) <= audio_root['direct']
            and all(audio_root.get(k, -1) >= 0 for k in ('policy', 'inputs', 'writes'))
            and audio_root.get('calls') == sum(audio_root[k] for k in ('direct', 'policy', 'inputs', 'writes'))
            and audio_root.get('stores') == 2 * audio_root['direct'] + 5 * locations)
    loop_root = result.get('loop_root')
    if loop_root:
        checks['loop_root'] = (
            0 <= loop_root.get('visible', -1) <= loop_root.get('direct', -1)
            and all(loop_root.get(k, -1) >= 0 for k in ('policy', 'inputs', 'writes'))
            and loop_root.get('calls') == sum(loop_root[k] for k in ('direct', 'policy', 'inputs', 'writes')))
    emitter = result.get('emitter_basis')
    if emitter:
        euler, product = (emitter.get(k, -1) for k in ('euler', 'product'))
        checks['emitter_basis'] = (
            min(euler, product) >= 0 and emitter.get('direct') == euler + product
            and all(emitter.get(k, -1) >= 0 for k in ('policy', 'inputs', 'writes'))
            and emitter.get('calls') == emitter['direct'] + emitter['policy'] + emitter['inputs'] + emitter['writes']
            and emitter.get('stores') == 16 * euler + 21 * product)
    reserve = result.get('hud_reserve')
    if reserve:
        direct, team, mask, vehicle = (reserve.get(k, -1) for k in ('direct', 'team', 'mask', 'vehicle'))
        checks['hud_reserve'] = (
            0 <= reserve.get('linked', -1) <= mask <= team <= direct and 0 <= vehicle <= direct
            and all(reserve.get(k, -1) >= 0 for k in ('policy', 'inputs', 'writes'))
            and reserve.get('calls') == direct + reserve['policy'] + reserve['inputs'] + reserve['writes']
            and reserve.get('stores') == 8 * direct + 2 * team + mask + vehicle)
    cast = result.get('cast_controls')
    if cast:
        mask, restore = cast.get('mask', -1), cast.get('restore', -1)
        skipped = ('policy', 'inputs', 'writes')
        checks['cast_controls'] = (
            min(mask, restore) >= 0 and all(cast.get(k, -1) >= 0 for k in skipped)
            and 0 <= cast.get('invalid', -1) <= restore
            and cast.get('calls') == mask + restore + sum(cast[k] for k in skipped)
            and cast.get('stores') == 16 * mask + 20 * restore + cast['invalid'])
    dynamic = result.get('dynamic_cpu')
    if dynamic:
        fields = ('requests', 'reuses', 'vertices', 'reused_vertices', 'updated_poses', 'updated_vertices')
        checks['dynamic_cpu'] = (
            all(dynamic.get(k, -1) >= 0 for k in fields)
            and dynamic['reuses'] + dynamic['updated_poses'] <= dynamic['requests']
            and dynamic['reused_vertices'] + dynamic['updated_vertices'] <= dynamic['vertices']
            and dynamic['updated_vertices'] >= 64 * dynamic['updated_poses']
            and bool(dynamic['updated_poses']) == bool(dynamic['updated_vertices']))
    skins = result.get('vehicle_section_skins')
    if skins:
        checks['vehicle_section_skins'] = (
            all(skins.get(k, -1) >= 0 for k in ('requests', 'compact', 'poses', 'corners', 'inputs', 'draws', 'selected'))
            and skins['requests'] >= skins['compact'] >= skins['draws'] >= skins['poses']
            and skins['corners'] >= 512 * skins['poses'] and skins['inputs'] <= skins['corners']
            and bool(skins['corners']) == bool(skins['poses']) and (skins['draws'] > 0 or not skins['selected']))
    deform = result.get('vehicle_section_deformation')
    if deform:
        fields = ('poses', 'deferred', 'inputs', 'selected', 'full', 'completed')
        checks['vehicle_section_deformation'] = (
            all(deform.get(k, -1) >= 0 for k in fields) and bool(skins)
            and deform['full'] <= deform['deferred'] <= deform['poses'] == skins.get('poses')
            and deform['deferred'] <= deform['inputs'] <= skins.get('inputs', -1)
            and bool(deform['deferred']) == bool(deform['inputs'])
            and deform['full'] <= deform['completed']
            and bool(deform['full']) == bool(deform['completed'])
            and deform['selected'] + deform['completed'] <= deform['inputs'])
    objects = result.get('render_object_rows')
    if objects:
        checks['render_object_rows'] = (
            0 <= objects.get('batches', -1) <= objects.get('queues', -1) <= objects.get('rows', -1)
            and objects['batches'] <= objects.get('validated', -1) <= objects['rows']
            and bool(objects['validated']) == bool(objects['batches'])
            and 0 <= objects.get('resolved', -1) <= objects.get('bodies', -1))
    links = result.get('model_cache_links')
    if links:
        checks['model_cache_links'] = (
            all(links.get(k, -1) >= 0 for k in ('contexts', 'checks', 'tables', 'stamps', 'repeated'))
            and links['checks'] == 2 * links['contexts'])
    for key in ('model_main_stores', 'model_light_stores'):
        writes = result.get(key)
        if writes:
            checks[key] = (writes.get('builds', 0) > 0
                           and all(writes.get(k, -1) >= 0 for k in ('direct', 'refused', 'ineligible'))
                           and writes.get('attempts') == writes['direct'] + writes['refused'] + writes['ineligible']
                           and writes['direct'] <= writes.get('bytes', -1) <= 4 * writes['direct'])
    swarm = result.get('swarm_inputs')
    if swarm:
        direct = swarm.get('swarm', -1) + swarm.get('particle', -1)
        empty, properties = swarm.get('empty', -1), swarm.get('properties', -1)
        checks['swarm_inputs'] = (
            all(swarm.get(k, -1) >= 0 for k in ('swarm', 'particle', 'scratch', 'policy', 'inputs', 'writes'))
            and swarm.get('calls') == direct + swarm['policy'] + swarm['inputs'] + swarm['writes']
            and swarm.get('faults') == 0 and 0 <= empty <= direct
            and direct - empty <= properties <= 8 * (direct - empty) + min(direct - empty, swarm['particle'])
            and swarm.get('stores') == 9 * empty + 11 * (direct - empty) + 4 * properties + swarm['scratch'])
    stamps = result.get('inline_bitmap_stamps')
    if stamps:
        direct, retained = stamps.get('direct', -1), stamps.get('retained', -1)
        checks['inline_bitmap_stamps'] = (
            all(stamps.get(k, -1) >= 0 for k in ('model', 'combat', 'ordinary', 'policy', 'declined', 'direct'))
            and stamps.get('mismatch') == stamps.get('reference') == 0
            and stamps['model'] + stamps['combat'] == direct + stamps['ordinary']
            and retained == direct + stamps['policy'] + stamps['declined']
            and retained <= direct + stamps['ordinary'] and 0 <= stamps.get('changed', -1) <= direct
            and stamps.get('bytes', -1) >= direct and bool(stamps['bytes']) == bool(direct))
    bounds = result.get('frame_sphere_bounds')
    if bounds:
        checks['frame_sphere_bounds'] = (
            all(bounds.get(k, -1) >= 0 for k in ('calls', 'policy', 'inputs', 'target', 'refused'))
            and bounds.get('stores', -1) == 10 * bounds['calls'])
    weld = result.get('weld_predicate')
    if weld:
        calls, normal, separation = (weld.get(k, -1) for k in ('calls', 'normal', 'separation'))
        checks['weld_predicate'] = (
            0 <= separation <= normal <= calls and 0 <= weld.get('rejected', -1) <= calls
            and weld.get('stores', -1) == 8 * calls + normal + separation
            and all(weld.get(k, -1) >= 0 for k in ('policy', 'layout', 'guarded')))
    nodes = result.get('move_nodes')
    if nodes:
        matrices, bounds, declined, faults = (nodes.get(k, -1) for k in ('matrices', 'bounds', 'declined', 'faults'))
        checks['move_nodes'] = (
            min(matrices, bounds, declined, faults) >= 0 and 0 <= nodes.get('changed', -1) <= bounds
            and nodes.get('calls', -1) == matrices + bounds + declined + faults
            and nodes.get('stores', -1) == 2 * (matrices + bounds + faults))
    eager = result.get('eager_node_storage')
    if eager:
        fills = [eager.get(k, -1) for k in ('unchanged', 'matrices', 'bounds', 'rebuilds', 'consumers')]
        checks['eager_node_storage'] = (
            min(fills) >= 0 and sum(fills) > 0 and eager.get('initialized', -1) == 16384 * sum(fills))
    consumers = result.get('consumer_node_storage')
    if consumers:
        calls = [consumers.get(k, -1) for k in ('deferred', 'updates', 'rebuilds', 'states', 'products')]
        initialized = consumers.get('initialized', -1)
        checks['consumer_node_storage'] = (
            min(calls) >= 0 and sum(calls) > 0 and consumers.get('full') == 16384 * sum(calls)
            and 0 <= initialized <= consumers['full'] and initialized % 256 == 0)
    storage = result.get('node_storage')
    if storage:
        matrices, bounds = storage.get('matrices', -1), storage.get('bounds', -1)
        checks['node_storage'] = (
            min(matrices, bounds) >= 0 and storage.get('full', -1) == 16384 * (matrices + bounds)
            and 0 <= storage.get('initialized', -1) <= storage['full'])
    rebuild = result.get('rebuild_storage')
    if rebuild:
        calls = rebuild.get('calls', -1)
        checks['rebuild_storage'] = (
            calls >= 0 and rebuild.get('full', -1) == 16384 * calls
            and 0 <= rebuild.get('initialized', -1) <= rebuild['full'])
    update = result.get('effect_update')
    if update:
        follow, activity, advance = (update.get(k, -1) for k in ('follow', 'activity', 'advance'))
        direct, declined = update.get('direct', -1), update.get('declined', -1)
        checks['effect_update'] = (
            min(follow, activity, advance, declined) >= 0 and direct == follow + activity + advance
            and update.get('calls', -1) == direct + declined
            and update.get('arguments', -1) == follow + activity + 2 * advance
            and update.get('stores', -1) == 2 * follow + activity + 3 * advance
            and 0 <= update.get('handles', -1) <= follow + advance and 0 <= update.get('steps', -1) <= advance)
    leaves = result.get('object_leaves')
    if leaves:
        direction, location, faults = (leaves.get(k, -1) for k in ('direction', 'location', 'faults'))
        checks['object_leaves'] = (
            min(direction, location, leaves.get('declined', -1)) >= 0 and 0 <= faults <= direction + location
            and leaves.get('calls', -1) == leaves.get('stores', -1) == direction + location
            and leaves.get('inputs', -1) == direction + 2 * location
            and 6 * max(0, direction - faults) <= leaves.get('spills', -1) <= 6 * direction)
    systems = result.get('effect_systems')
    if systems:
        visits, first, following = (systems.get(k, -1) for k in ('systems', 'first', 'following'))
        direct, declined = systems.get('direct', -1), systems.get('declined', -1)
        checks['effect_systems'] = (
            min(visits, first, following, declined) >= 0 and direct == visits + first + following
            and systems.get('calls', -1) == direct + declined
            and systems.get('stores', -1) == 2 * visits + 4 * (first + following)
            and 0 <= systems.get('handles', -1) <= visits
            and 0 <= systems.get('effects', -1) <= systems.get('modes', -1) <=
            systems.get('cursors', -1) <= first + following)
    machine = result.get('machine_property')
    if machine:
        absent, unknown, found, policy, inputs, writes = (
            machine.get(k, -1) for k in ('absent', 'unsupported', 'published', 'policy', 'inputs', 'writes'))
        checks['machine_property'] = (
            min(absent, unknown, found, policy, inputs, writes) >= 0
            and machine.get('calls', -1) == absent + unknown + found + policy + inputs + writes
            and machine.get('stores', -1) == 6 * absent + 9 * unknown + 11 * found)
    bounds = result.get('convex_bounds')
    if bounds:
        direct, policy, frame, target, faults = (
            bounds.get(k, -1) for k in ('direct', 'policy', 'frame', 'target', 'faults'))
        checks['convex_bounds'] = (
            min(direct, policy, frame, target, faults) >= 0 and bounds.get('reads', -1) == 3 * direct
            and bounds.get('calls', -1) == direct + policy + frame + target + faults)
    slots = result.get('kind_slots')
    if slots:
        direct, policy, inputs, writes, matched, listed, empty, found = (
            slots.get(k, -1) for k in ('direct', 'policy', 'inputs', 'writes', 'matched', 'listed', 'empty', 'found'))
        checks['kind_slots'] = (
            min(direct, policy, inputs, writes, matched, listed, empty, found) >= 0
            and slots.get('calls', -1) == direct + policy + inputs + writes
            and direct == matched + listed + empty + found
            and slots.get('stores', -1) == 4 * direct + matched + listed)
    orientation = result.get('orientation')
    if orientation:
        direct, attached, flagged, definitions, upright, policy, inputs, writes, floating = (
            orientation.get(k, -1) for k in ('direct', 'attached', 'flagged', 'definitions', 'upright',
                                              'policy', 'inputs', 'writes', 'floating'))
        checks['orientation'] = (
            min(attached, flagged, definitions, upright, policy, inputs, writes, floating) >= 0
            and direct == attached + flagged + definitions + upright and orientation.get('stores', -1) == 4 * direct
            and orientation.get('calls', -1) == direct + policy + inputs + writes + floating)
    supports = result.get('hull_support')
    if supports:
        first, second, boxes, policy, frame, target, faults = (
            supports.get(k, -1) for k in ('first', 'second', 'boxes', 'policy', 'frame', 'target', 'faults'))
        direct = first + second + boxes
        checks['hull_support'] = (
            min(first, second, boxes, policy, frame, target, faults) >= 0 and supports.get('reads', -1) == 2 * direct
            and supports.get('calls', -1) == direct + policy + frame + target + faults)
    records = result.get('record_steps')
    if records:
        direct, found, exhausted, policy, frame, faults = (
            records.get(k, -1) for k in ('direct', 'records', 'exhausted', 'policy', 'frame', 'faults'))
        checks['record_steps'] = (
            min(found, exhausted, policy, frame, faults) >= 0 and direct == found + exhausted
            and records.get('calls', -1) == direct + policy + frame + faults)
    resets = result.get('attachment_resets')
    if resets:
        calls = resets.get('calls', -1)
        checks['attachment_resets'] = (
            min(calls, resets.get('declined', -1)) >= 0 and resets.get('inputs', -1) == 5 * calls
            and resets.get('stores', -1) == 42 * calls)
    for key in ('camera_product', 'attachment_product'):
        product = result.get(key)
        if product:
            calls = product.get('calls', -1)
            checks[key] = (
                min(calls, product.get('declined', -1)) >= 0 and product.get('inputs', -1) == 2 * calls
                and product.get('stores', -1) == 11 * calls)
    pairs = result.get('agent_pairs')
    if pairs:
        calls, faults = (pairs.get(k, -1) for k in ('calls', 'faults'))
        checks['agent_pairs'] = (
            min(calls, faults, pairs.get('policy', -1), pairs.get('layout', -1)) >= 0
            and pairs.get('inputs', -1) == 2 * (calls + faults)
            and pairs.get('stores', -1) == 9 * (calls + faults))
    damage = result.get('damage_marker')
    if damage:
        checks['damage_marker'] = all(damage.get(k, -1) >= 0 for k in ('calls', 'policy', 'refused'))
    camera = result.get('camera_basis')
    if camera:
        calls, direct, declined, faults = (camera.get(k, -1) for k in ('calls', 'direct', 'declined', 'faults'))
        axes, reads, stores = (camera.get(k, -1) for k in ('axes', 'fields', 'stores'))
        # A fault on a constant or fallback axis happens after the first
        # pair of vector reads and 4 to 9 writes, before the final cross.
        checks['camera_basis'] = (
            min(direct, declined, faults, axes) >= 0 and calls == direct + declined + faults
            and axes <= direct and reads == 8 * direct + 2 * faults
            and 4 * faults <= stores - (7 * direct + 4 * axes) <= 9 * faults)
    targets = result.get('aim_targets')
    if targets:
        # One 1AE240 attempt completes the walk or resumes the checked
        # chain at the first nonterminal, eligible or unproved root.
        calls, batches, direct, finished = (targets.get(k, -1) for k in ('calls', 'batches', 'direct', 'finished'))
        checked = [targets.get(k, -1) for k in ('policy', 'frame', 'writes', 'input', 'candidate', 'sibling')]
        rejected = [targets.get(k, -1) for k in ('type', 'header', 'object')]
        entered = targets.get('entered', -1)
        checks['aim_targets'] = (
            min(finished, *checked, *rejected) >= 0 and finished + entered <= batches <= calls
            and calls == finished + sum(checked) and entered == checked[-2] + checked[-1]
            and direct == sum(rejected) and batches <= direct + entered <= 2048 * batches
            and targets.get('shared', -1) == 7 * (direct + entered - batches)
            and targets.get('stores', -1) == 20 * direct + 12 * entered)
    aim = result.get('camera_aim')
    if aim:
        calls, direct, declined, faults = (aim.get(k, -1) for k in ('calls', 'direct', 'declined', 'faults'))
        checks['camera_aim'] = (
            min(direct, declined, faults) >= 0 and calls == direct + declined + faults
            and aim.get('inputs', -1) == 3 * (direct + faults)
            and 2 * direct <= aim.get('reads', -1) <= 2 * (direct + faults)
            and aim.get('returns', -1) == direct and aim.get('stores', -1) == 4 * (direct + faults))
    flood = result.get('sphere_flood')
    if flood:
        calls = flood.get('calls', -1)
        checks['sphere_flood'] = (
            0 <= flood.get('faults', -1) <= calls and 0 <= flood.get('invalidated', -1) <= calls
            and 0 <= flood.get('machine', 0) <= calls
            and all(flood.get(k, -1) >= 0 for k in ('visits', 'policy', 'declined'))
            and flood.get('inputs', -1) == 5 * calls and flood.get('stores', -1) == 7 * calls)
    facing = result.get('facing_basis')
    if facing:
        direct, policy, inputs = (facing.get(k, -1) for k in ('direct', 'policy', 'inputs'))
        checks['facing_basis'] = (
            min(direct, policy, inputs) >= 0 and facing.get('calls', -1) == direct + policy + inputs
            and facing.get('components', -1) == 6 * direct and facing.get('reads', -1) == 18 * direct
            and facing.get('stores', -1) == 19 * direct)
    update = result.get('collection_update')
    if update:
        direct, policy, layout, guarded = (update.get(k, -1) for k in ('direct', 'policy', 'layout', 'guarded'))
        checks['collection_update'] = (
            min(direct, policy, layout, guarded) >= 0 and update.get('calls', -1) == direct + policy + layout + guarded
            and update.get('arguments', -1) == 3 * direct and update.get('fields', -1) == 4 * direct
            and update.get('stores', -1) == 9 * direct)
    sphere = result.get('player_sphere')
    if sphere:
        direct, declined, faults = (sphere.get(k, -1) for k in ('direct', 'declined', 'faults'))
        claims, reads, returns = (sphere.get(k, -1) for k in ('claims', 'reads', 'returns'))
        invalidated = sphere.get('invalidated', -1)
        checks['player_sphere'] = (
            min(direct, declined, faults, reads) >= 0 and sphere.get('calls', -1) == direct + declined + faults
            and sphere.get('inputs', -1) == 7 * (direct + faults) and sphere.get('stores', -1) == 11 * (direct + faults)
            and 0 <= sphere.get('resumes', -1) <= claims <= direct + faults
            and 0 <= returns <= min(direct, claims) and 0 <= invalidated <= direct + faults
            and (faults > 0 or invalidated > 0 or (returns == claims == direct and reads >= 5 * direct)))
    gameplay = result.get('gameplay_rays')
    if gameplay:
        counts = [gameplay.get(k, -1) for k in ('raised', 'center', 'segment', 'target', 'muzzle',
                                               'offset', 'shifted', 'occlusion', 'faults')]
        checks['gameplay_rays'] = (
            min(*counts, gameplay.get('policy', -1), gameplay.get('inputs', -1)) >= 0
            and gameplay.get('arguments', -1) == 6 * sum(counts))
    power = result.get('steering_power')
    if power:
        calls, faults, updates, bound = (power.get(k, -1) for k in ('calls', 'faults', 'updates', 'bound'))
        checks['steering_power'] = (
            0 <= bound <= updates and min(calls, faults) >= 0 and (bound > 0 or not (calls + faults))
            and all(power.get(k, -1) >= 0 for k in ('policy', 'remap', 'layout', 'values'))
            and power.get('inputs', -1) == 2 * (calls + faults)
            and power.get('stores', -1) == 7 * (calls + faults))
    rotation = result.get('marker_rotation')
    if rotation:
        calls = rotation.get('calls', -1)
        checks['marker_rotation'] = (
            calls >= 0 and rotation.get('inputs', -1) == 4 * calls and rotation.get('stores', -1) == 13 * calls
            and all(rotation.get(k, -1) >= 0 for k in
                    ('unbound', 'observed', 'remap', 'policy', 'bounds', 'aliases', 'writes')))
    for key in ('simplex', 'collection_simplex'):
        stages = result.get(key)
        if stages:
            checks[key] = all(
                0 <= stages.get('hull_' + k, -1) <= stages.get(k, -1)
                and (key != 'collection_simplex' or stages['hull_' + k] == 0)
                for k in ('initialized', 'first', 'last_first'))
    vehicle = result.get('vehicle_calls')
    if vehicle:
        animated = vehicle.get('animation', -1)
        driven, idle = vehicle.get('suspension', -1), vehicle.get('idle', -1)
        total = animated + driven + idle
        requests = vehicle.get('requests', -1)
        resolves = vehicle.get('resolves', -1)
        faults, returns = vehicle.get('faults', -1), vehicle.get('returns', -1)
        checks['vehicle_calls'] = (
            min(animated, driven, idle, faults, returns, vehicle.get('policy', -1),
                vehicle.get('remap', -1), vehicle.get('layout', -1)) >= 0
            and faults + returns <= total and 0 <= requests <= animated
            and 0 <= resolves <= animated and vehicle.get('resolve_fields', -1) == 3 * resolves
            and vehicle.get('handles', -1) == total and vehicle.get('stores', -1) == 3 * total
            and vehicle.get('fields', -1) == 3 * requests and vehicle.get('writes', -1) == 4 * requests)
    for key in ('effect_scalar_transfer', 'contrail_scalar_transfer'):
        scalar = result.get(key)
        if not scalar:
            continue
        direct, declined = scalar.get('direct', -1), scalar.get('declined', -1)
        checks[key] = (
            min(direct, declined) >= 0 and scalar.get('calls', -1) == direct + declined
            and scalar.get('inputs', -1) == 3 * direct and scalar.get('stores', -1) == 11 * direct)
    for key in ('effect_parts_transfer', 'effect_body_transfer'):
        effect = result.get(key)
        if not effect:
            continue
        direct, declined = effect.get('direct', -1), effect.get('declined', -1)
        checks[key] = (
            min(direct, declined) >= 0 and effect.get('calls', -1) == direct + declined
            and effect.get('stores', -1) == 4 * direct)
        if key == 'effect_parts_transfer':
            # Calls to children may change the original fields. Read them
            # again in order rather than charging them as argument reuse.
            checks[key] &= effect.get('handles', -1) == direct and all(
                effect.get(k, -1) >= 0 for k in ('repeats', 'locations', 'scales', 'fields', 'ordered'))
        else:
            roots, lights = effect.get('roots', -1), effect.get('lights', -1)
            checks[key] &= (min(roots, lights) >= 0 and roots + lights == direct
                            and 0 <= effect.get('hits', -1) <= effect.get('masks', -1) <= direct)
    locations = result.get('world_effect_locations')
    if locations:
        batches, direct, empty, copies, products, inputs, adjustments, verified = (
            locations.get(k, -1) for k in
            ('batches', 'direct', 'empty', 'copies', 'products', 'inputs', 'adjustments', 'verified'))
        checks['world_effect_locations'] = (
            min(batches, direct, empty, copies, products, inputs, adjustments, verified) >= 0
            and batches == direct + inputs + adjustments and empty <= direct and verified <= direct
            and (direct == empty) == (copies + products == 0) and copies + products >= direct - empty)
    records = result.get('record_views')
    if records:
        calls, faults = records.get('calls', -1), records.get('faults', -1)
        checks['record_views'] = (
            min(calls, faults, *(records.get(k, -1) for k in ('policy', 'layout', 'clock'))) >= 0
            and records.get('inputs', -1) == 6 * (calls + faults)
            and records.get('stores', -1) == 22 * (calls + faults))
    basis = result.get('effect_basis_transfer')
    if basis:
        direct = basis.get('direct', -1)
        refusals = [basis.get(k, -1) for k in ('policy', 'inputs', 'aliases', 'writes')]
        checks['effect_basis_transfer'] = (
            min(direct, *refusals) >= 0 and basis.get('calls', -1) == direct + sum(refusals)
            and basis.get('views', -1) == 2 * direct and basis.get('stores', -1) == 11 * direct)
    view_models = result.get('view_model_roots')
    if view_models:
        checks['view_model_roots'] = (
            all(view_models.get(k, -1) >= 0 for k in ('calls', 'published', 'direct', 'faults', 'stores'))
            and view_models['faults'] <= view_models['direct'] <= view_models['published'] <= view_models['calls']
            and view_models['stores'] == 5 * view_models['published'])
    for key in ('first_person_models', 'channel_seeks'):
        packet = result.get(key)
        if packet:
            direct = packet.get('direct', -1)
            refusals = [packet.get(k, -1) for k in ('policy', 'inputs', 'writes')]
            checks[key] = (
                min(refusals) >= 0 and 0 <= packet.get('faults', -1) <= direct
                and packet.get('calls', -1) == direct + sum(refusals))
            if key == 'channel_seeks':
                checks[key] &= 0 <= packet.get('resources', -1) <= direct
    parent = result.get('marker_parents')
    if parent:
        outcomes = [parent.get(k, -1) for k in ('direct', 'unbound', 'observed', 'cursor', 'policy',
                                               'packet', 'audio_fp', 'callback', 'inputs', 'writes')]
        # One call can differ in both control words and both status words.
        # Count calls once and test the independent reasons separately.
        differences = [parent.get(k, -1) for k in ('control', 'status', 'mxcsr_control', 'mxcsr_status', 'backend')]
        policies = [parent.get('policy_' + k, -1) for k in (
            'bank', 'table', 'binding', 'world', 'owner', 'literal', 'trace', 'handler', 'vehicle_batch', 'vehicle_route')]
        synced = parent.get('synced', -1)
        checks['marker_parents'] = (
            min(outcomes) >= 0 and parent.get('calls', -1) == sum(outcomes)
            and min(policies) >= 0 and sum(policies) == parent['policy']
            and 0 <= synced <= parent['direct'] and min(differences) >= 0
            and max(differences) <= synced + parent['audio_fp'] <= sum(differences))
    markers = result.get('audio_markers')
    if markers:
        checks['audio_markers'] = (
            0 <= markers.get('faults', -1) <= markers.get('calls', -1)
            and min(markers.get('occupied', -1), markers.get('policy', -1)) >= 0)
    gain = result.get('portal_gain')
    if gain:
        direct, declined = gain.get('direct', -1), gain.get('declined', -1)
        checks['portal_gain'] = (
            min(direct, declined) >= 0 and gain.get('calls', -1) == direct + declined
            and gain.get('stores', -1) == 4 * direct and gain.get('inputs', -1) == 3 * direct
            and gain.get('returns', -1) == direct)
    iterator = result.get('iterator_transfer')
    if iterator:
        clusters, colors, sounds = (iterator.get(k, -1) for k in ('clusters', 'colors', 'sounds'))
        direct, declined = iterator.get('direct', -1), iterator.get('declined', -1)
        checks['iterator_transfer'] = (
            min(clusters, colors, sounds, declined) >= 0 and direct == clusters + colors + sounds
            and iterator.get('calls', -1) == direct + declined
            and iterator.get('stores', -1) == 4 * (clusters + colors)
            and 0 <= iterator.get('returns', -1) <= direct
            and 0 <= iterator.get('effects', -1) <= iterator.get('modes', -1) <= iterator.get('cursors', -1) <= direct)
    attach = result.get('attachment_marker')
    if attach:
        calls, faults = attach.get('calls', -1), attach.get('faults', -1)
        checks['attachment_marker'] = (
            0 <= faults <= calls and attach.get('declined', -1) >= 0
            and calls - faults <= attach.get('inputs', -1) <= calls
            and attach.get('stores', -1) == 4 * calls)
    for key, first, second in (('particle_rays', 'contact', 'swarm'), ('lightmap_rays', 'primary', 'secondary')):
        rays = result.get(key)
        if rays:
            count, other, faults = (rays.get(k, -1) for k in (first, second, 'faults'))
            checks[key] = (
                min(count, other, faults, rays.get('policy', -1), rays.get('inputs', -1)) >= 0
                and rays.get('arguments', -1) == 6 * (count + other + faults))
    emitters = result.get('audio_emitters')
    if emitters:
        calls, locations, faults = (emitters.get(k, -1) for k in ('calls', 'locations', 'faults'))
        checks['audio_emitters'] = (
            min(calls, locations, faults, emitters.get('declined', -1)) >= 0
            and emitters.get('stores', -1) == calls + locations
            and emitters.get('inputs', -1) == 2 * (calls + locations)
            and 0 <= emitters.get('returns', -1) == calls + locations - faults)
    event = result.get('event_transfer')
    if event:
        direct, inputs, declined = (event.get(k, -1) for k in ('direct', 'inputs', 'declined'))
        checks['event_transfer'] = (
            declined >= 0 and event.get('calls', -1) == direct + declined
            and 0 <= inputs <= direct and 0 <= event.get('returns', -1) <= direct
            and event.get('stores', -1) == 2 * (direct + inputs))
    callers = result.get('node_callers')
    if callers:
        paths = [callers.get(k, -1) for k in ('machine', 'device', 'factory', 'scale', 'attach')]
        calls, faults = callers.get('calls', -1), callers.get('faults', -1)
        checks['node_callers'] = (
            min(*paths, faults, callers.get('declined', -1)) >= 0 and calls == sum(paths)
            and callers.get('stores', -1) == 2 * (calls + faults))
    audio = result.get('object_audio')
    if audio:
        emitters, requests, faults = (audio.get(k, -1) for k in ('emitters', 'requests', 'faults'))
        checks['object_audio'] = (
            min(emitters, requests, faults, audio.get('declined', -1)) >= 0
            and audio.get('stores', -1) == 9 * requests
            and audio.get('inputs', -1) == 2 * emitters + 8 * requests
            and 0 <= audio.get('returns', -1) == emitters + requests - faults)
    transfer = result.get('effect_transfer')
    if transfer:
        tails, updates, locations = (transfer.get(k, -1) for k in ('tails', 'updates', 'locations'))
        direct, declined = transfer.get('direct', -1), transfer.get('declined', -1)
        checks['effect_transfer'] = (
            min(tails, updates, locations, declined) >= 0 and direct == tails + updates + locations
            and transfer.get('calls', -1) == direct + declined and transfer.get('steps', -1) == updates
            and transfer.get('stores', -1) == 4 * tails + 2 * (updates + locations)
            and 0 <= transfer.get('frame_returns', -1) <= tails
            and 0 <= transfer.get('matrix_returns', -1) <= locations)
    inputs = result.get('geometry_inputs')
    if inputs:
        attempts, posted, entered, direct, fields, reloads, stores = (
            inputs.get(k, -1) for k in ('attempts', 'posted', 'entered', 'direct', 'fields', 'reloads', 'stores'))
        # Count complete deliveries only. A decline partway through a
        # group leaves that group's stores to the checked accounting.
        checks['geometry_inputs'] = (
            0 <= reloads <= direct <= entered <= posted <= attempts and direct <= fields <= 2 * direct
            and stores == 4 * posted + 2 * direct)
    geometry = result.get('geometry_reads')
    if geometry:
        calls = geometry.get('calls', -1)
        requests, resident, acquired = (geometry.get(key, -1) for key in ('requests', 'resident', 'acquired'))
        checks['geometry_reads'] = (
            0 <= geometry.get('faults', -1) <= calls and geometry.get('stores', -1) == 8 * calls
            and geometry.get('fields', -1) == 14 * calls
            and 0 <= resident <= requests and 0 <= acquired <= min(calls, requests - resident)
            and min(geometry.get(k, -1) for k in ('policy', 'layout', 'allocation')) >= 0)
    person = result.get('first_person_callers')
    if person:
        update, activity, inventory = (person.get(k, -1) for k in ('update', 'activity', 'inventory'))
        checks['first_person_callers'] = (
            min(update, activity, inventory, person.get('declined', -1)) >= 0
            and 0 <= person.get('faults', -1) <= person.get('calls', -1) == update + activity + inventory
            and person.get('stores', -1) == 2 * update + 4 * (activity + inventory))
    submission = result.get('marked_submission')
    if submission:
        direct, declined = submission.get('direct', -1), submission.get('declined', -1)
        checks['marked_submission'] = (
            declined >= 0 and submission.get('calls', -1) == direct + declined
            and submission.get('arguments', -1) == 2 * direct and submission.get('stores', -1) == 3 * direct
            # 17CB84 reloads the handle for each accepted lens, up to 64 per submission.
            and 0 <= submission.get('handle_fallback', -1) <= submission.get('handle_reads', -1) <= 64 * direct)
    return checks


def cull_work_evidence(work, *, reference=False, required=False):
    """One mask covers 512 words. Linear reuse requires an adjacent input with identical FP state."""
    if not work:
        return not required
    models, bsp, reads, scans, changed = (work.get(k, -1) for k in
        ('models', 'bsp', 'arena_read_words', 'arena_scan_words', 'changed_words'))
    inputs, matrices, blocks, dirty = (work.get(k, -1) for k in
        ('reused_inputs', 'reused_matrices', 'compared_blocks', 'changed_blocks'))
    if not (min(models, bsp) >= 0 and reads >= scans == 512 * (models + bsp) and 0 <= changed <= scans
            and 0 <= inputs <= min(models, work.get('adjacent_inputs', -1), work.get('same_fp_inputs', -1))
            and 2 * inputs <= matrices <= min(work.get('adjacent_matrices', -1), work.get('same_fp_matrices', -1))
            and bool(inputs) == bool(matrices) and (not required or scans > 0)):
        return False
    if reference:
        return inputs == matrices == blocks == dirty == 0
    return (blocks == scans // 16 and 0 <= dirty <= blocks and dirty <= changed <= dirty * 16)


def shadow_fp_evidence(transfers, fp):
    joined = sum(transfers.get(site, {}).get('joined', 0) for site in ('134e2a', '134ee0'))
    if not fp:
        return not joined
    retained, transferred = fp.get('retained', -1), fp.get('transferred', -1)
    return min(retained, transferred) >= 0 and retained + transferred == joined


def receiver_transfers(log):
    """Each executor reports its copies separately when its thread exits."""
    result = {}
    for site, calls, words, joined in re.findall(
            r'Receiver grouped transfer: site=0x([0-9a-f]+) calls=(\d+) words=(\d+)\b(?: joined=(\d+)\b)?', log):
        counts = result.setdefault(site, dict(calls=0, words=0))
        counts['calls'] += int(calls)
        counts['words'] += int(words)
        if joined:
            if site not in ('134e2a', '134ee0') or int(joined) > int(calls) or int(words) != 5 * int(calls):
                raise ValueError('Invalid combined shadow object call')
            counts['joined'] = counts.get('joined', 0) + int(joined)
    return result


def rejection_stack_evidence(objects, writes):
    # The five parent words belong to the two cluster callers. The four
    # object saves, fourteen geometry inputs, six sphere stores and trailing
    # byte are common to all accepted returns, including the child-only path.
    returns = objects.get('object_returns', 0)
    return (not writes if returns == 0 else
            returns > 0 and writes.get('calls') == returns and writes.get('stores') == 25 * returns)


def shadow_object_evidence(transfers, objects, required):
    # The two sites each push four arguments and a return address. A
    # combined rejection is also counted by the existing sphere test.
    first, second = (transfers.get(site) for site in ('134e2a', '134ee0'))
    if first is None and second is None:
        return not required
    if not first or not second or any('joined' not in row or row['words'] != 5 * row['calls']
                                      for row in (first, second)):
        return False
    joined = first['joined'] + second['joined']
    return int(required) <= joined <= objects.get('object_returns', 0)


def shadow_view_evidence(transfers, required):
    # A direct shadow setup writes 46 scalar words and one 111-word
    # camera. The camera copy site also serves views with up to six cameras.
    setup = transfers.get('134c39')
    copies = transfers.get('135768')
    if not setup and not copies:
        return not required
    if not setup or not copies:
        return False
    calls, cameras = setup['calls'], copies['calls']
    return (calls >= int(required) and setup['words'] == 46 * calls
            and cameras >= calls and copies['words'] % 111 == 0
            and cameras <= copies['words'] // 111 <= calls + 6 * (cameras - calls))


def digest(rows):
    return hashlib.sha256(json.dumps(rows, separators=(',', ':')).encode()).hexdigest()


def first_change(a, b):
    for index, (left, right) in enumerate(zip(a, b)):
        if left != right:
            return index
    return None if len(a) == len(b) else min(len(a), len(b))


def bank_evidence(path, log):
    # Reuse the independent full-capacity decoder. It visits inactive slots
    # and validates every transparent allocation, including empty queues.
    transparent = []
    with path.open('rb') as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as data:
        contexts = command_records(data, transparent)
    counts = {}
    for site in ('light', 'shadow'):
        row = counters(log, f'Site40E80 {site} stats:')
        if not row or any(row.get(k) != 0 for k in
                          ('reference', 'comparisons', 'mismatched_calls', 'fp_mismatches')):
            raise ValueError(f'No clean native {site} site receipt')
        counts[site] = row['native']
    # Effect-light receivers also write the secondary bank directly via
    # source_live_effect_light_commands_tu15. Its counter is constructed on
    # first use, so a view set without these receivers emits no line.
    counts['live_light'] = 0
    if 'Light40E80 stats:' in log:
        row = counters(log, 'Light40E80 stats:')
        if row.get('reference') != 0 or row.get('native', 0) <= 0:
            raise ValueError('No clean native live-light receipt')
        counts['live_light'] = row['native']
    records = sum(contexts.values())
    if records != len(transparent) or not all(has_pool for _, _, has_pool in transparent):
        raise ValueError('Incomplete transparent command coverage')
    counts['main'] = contexts.get(0x556e18, 0)
    if (records != sum(counts.values()) or
            contexts.get(0x5598f8, 0) != counts['light'] + counts['live_light'] + counts['shadow']):
        raise ValueError(f'Unaccounted command records {contexts} with sites {counts}')
    return dict(counts=counts, sha256=parity.file_sha256(path), bytes=path.stat().st_size,
                transparent_peak=max(n for _, n, _ in transparent))


def endpoint(log, case):
    # Preserve duplicate, ordered light records, receiver counts, both final
    # random streams, attachment diagnostics and the actual local cameras'
    # player/first-person rows. The two paths must emit the same complete line.
    rows = [line for line in log.splitlines() if line.startswith('Input capture tick=')]
    if len(rows) != 1:
        return None
    line = rows[0]
    numbers = {key: int(value) for key, value in re.findall(
        r'\b(tick|capture_tick_cadence|capture_auxiliary_start|capture_auxiliary_final|'
        r'capture_primary_final|world_particles|registered_lights)=(\d+)', line)}
    views = [int(view) for view in re.findall(r'\blight_view=(\d+)', line)]
    players = re.findall(r'\bplayer_position=([^ ]+)', line)
    if (len(numbers) != 7 or numbers['tick'] != case.tick or numbers['capture_tick_cadence'] != 1
            or views != list(range(case.players)) or len(players) != case.players):
        return None
    return dict(**numbers, views=views, sha256=hashlib.sha256(line.encode()).hexdigest())


def host_spans(path, case, displays):
    """Check wall-clock containment, independently of the machine's speed."""
    with path.open(newline='') as stream:
        rows = list(csv.DictReader(stream, delimiter='\t'))
    if len(rows) != displays:
        raise ValueError(f'Expected {displays} timing rows, found {len(rows)}')
    spans = ['host_common_ms'] + [
        f'host_view{index}_{field}_ms' for index in range(case.players)
        for field in ('camera_lighting', 'static_world', 'objects', 'body', 'first_person', 'hud')]
    peak = 0.
    for row in rows:
        frame = row['frame']
        total = float(row['host_pre_render_ms'])
        shared = float(row['host_shared_pre_view_ms'])
        parts = [float(row[key]) for key in spans]
        # The first camera includes the shared preparation interval. Native
        # subtimers nest in these spans and cannot be added a second time.
        # The timing writer rounds each column separately to six digits.
        tolerance = 0.001 + 0.00002 * total
        if (int(row['host_views']) != case.players or not math.isfinite(total) or total <= 0
                or not 0 <= shared <= parts[1] + tolerance
                or not all(math.isfinite(x) and x >= 0 for x in parts)
                or sum(parts) > total + tolerance):
            raise ValueError(f'Frame {frame} reported view work outside its preparation interval')
        peak = max(peak, sum(parts) / total)
    return dict(displays=displays, maximum_coverage=peak)


def executor_evidence(log, case, displays, checks, finish_order=None):
    pipeline = counters(log, 'Local preparation ')
    publication = counters(log, 'Local render publication: ')
    checks['independent'] = (
        log.splitlines().count('Local presentation executor: independent') == 1
        and not any(message in log for message in (
            'Multiplayer ambience:', 'crossed its executor', 'used from foreign thread'))
        and publication.get('samples') == pipeline.get('frames') == displays
        and pipeline.get('steps') == case.tick - 1
        and pipeline.get('packets') == displays * case.players
        # Only the final screenshot owns a synchronous packet in these captures.
        and pipeline.get('independent_packets') == (displays - 1) * case.players
        and pipeline.get('pending_listeners') == (displays - 1) * case.players
        and (case.players == 1 or pipeline.get('sealed_roots') == 0)
        and 0 < pipeline.get('independent_ns', 0) <= pipeline.get('prepare_ns', 0)
        and 0 <= pipeline.get('overlap_ns', -1) <= pipeline.get('independent_ns', 0)
        and 0 <= pipeline.get('draw_overlap_ns', -1)
        and pipeline.get('step_ns', 0) >= pipeline.get('overlap_ns', 0) + pipeline.get('draw_overlap_ns', 0)
        and 0 <= pipeline.get('overlapping_steps', -1) <= case.tick - 1
        and 0 <= pipeline.get('draw_steps', -1) <= case.tick - 1)
    retained = {key: counters(log, prefix) for key, prefix in (
        ('palettes', 'Retained model palettes '),
        ('units', 'Retained model draws '),
        ('lighting', 'Retained model lighting '),
        ('sections', 'Retained model sections '),
        ('objects', 'Shadow 135970 objects '),
        ('instances', 'Shadow 135970 instances '),
        ('plans', 'Shadow ordered plans '))}
    # Short split and repeated schedules can service a command entirely
    # during draw. Require CPU overlap on the long one-command-per-display
    # trace. Never require the split-camera policy to produce fixed shadows.
    if finish_order:
        checks['forced_order'] = (pipeline.get(finish_order + '_first') == displays
                                  and pipeline.get('draw_overlap_ns') == 0)
    if case == CASES['moving']:
        if not finish_order:
            checks['overlap'] = pipeline.get('overlapping_steps', 0) > 0 and pipeline.get('overlap_ns', 0) > 0
        units, lighting = retained['units'], retained['lighting']
        checks['pose_reuse'] = (
            0 < units.get('deferred', 0) <= units.get('reposed', 0)
            and units.get('unchanged', 0) > 0
            and units['reposed'] + units['unchanged'] <= units.get('selections', 0))
        checks['lighting_reuse'] = (
            0 < lighting.get('new_frames', 0) <= lighting.get('hits', 0)
            and lighting.get('unavailable') == lighting.get('refused') == 0)
    if case in (CASES['effects'], CASES['moving']):
        checks['model_reuse'] = (
            retained['palettes'].get('hits', 0) > 0
            and 0 < retained['sections'].get('new_frames', 0) <= retained['sections'].get('hits', 0))
        checks['shadow_reuse'] = (
            pipeline.get('sealed_roots', 0) > 0
            and 0 < retained['plans'].get('reused_draws', 0) <= retained['plans'].get('draws', 0))
    if case == CASES['effects']:
        objects = retained['objects']
        checks['shadow_rejections'] = (
            0 < objects.get('object_returns', 0) <= objects.get('rejected', 0)
            and objects.get('object_exact', 0) > 0 and objects.get('object_refreshed', 0) > 0
            and objects['object_exact'] + objects['object_refreshed'] == objects['object_returns']
            and 0 < retained['instances'].get('reused', 0) <= retained['instances'].get('rejected', 0))
    return dict(pipeline=pipeline, publication=publication, retained=retained)


def cluster_visit_evidence(serial, candidate, *, displays, paired, require_ahead=False):
    """Fixed replay samples the initial BSP and every accepted display."""
    keys = ('samples', 'missing', 'busy', 'ahead', 'next', 'order')
    complete = (all(type(candidate.get(k)) is int and candidate[k] >= 0 for k in keys)
                and displays > 0 and candidate['samples'] == displays + 1
                and candidate['missing'] == candidate['busy'] == 0 and candidate['order'] < 1 << 64
                and candidate['next'] <= candidate['ahead'] <= 512 * candidate['samples'])
    if require_ahead:
        complete = complete and candidate['ahead'] > 0
    matches = {'cluster_visit_bank': complete}
    if paired:
        matches['cluster_visit_order'] = complete and all(candidate[k] == serial.get(k) for k in keys)
    return matches


def deferred_node_evidence(serial, candidate, *, displays, completed, paired):
    """Each displayed command returns at most 256 orientations per completed object."""
    keys = ('samples', 'pending', 'completed', 'bytes', 'order')
    complete = (all(type(candidate.get(k)) is int and candidate[k] >= 0 for k in keys)
                and candidate['samples'] == displays > 0
                and 0 < candidate['completed'] == completed <= candidate['pending'] <= displays * 65536
                and 32 * completed <= candidate['bytes'] <= 32 * 256 * completed
                and candidate['bytes'] % 32 == 0 and candidate['order'] < 1 << 64)
    matches = {'deferred_node_bank': complete}
    if paired:
        matches['deferred_node_order'] = complete and all(candidate[k] == serial.get(k) for k in keys)
    return matches


def visibility_totals(log, view):
    label = f'Render visibility {view}: '
    result = executor_totals(log, label)
    if result and view == 'secondary':
        # Thread exit order can change. Compare each executor's ordered
        # stream intact so two different hashes cannot cancel in a sum.
        result['streams'] = sorted(
            [row.get(k, -1) for k in ('queries', 'order', 'decision_order')]
            for line in log.splitlines() if label in line
            for row in (counters(line, label),))
    return result


def visibility_evidence(serial, candidate, *, paired):
    """Compare all available views, including passes with zero accepted objects."""
    matches = {}
    fields = ('queries', 'tested', 'order', 'queued', 'accepted', 'rejected', 'merged')
    if paired:
        matches['view_presence'] = (bool(serial.get('main')) and bool(candidate.get('main'))
                                    and set(serial) == set(candidate) == {'main', 'light', 'secondary'}
                                    and all(bool(candidate[k]) == bool(row) for k, row in serial.items()))
    for view, counts in candidate.items():
        if not counts:
            continue
        matches[view + '_before_nodes'] = (
            all(counts.get(k, -1) >= 0 for k in fields if k != 'order')
            and counts.get('node_requests') == counts.get('pose_builds') == 0
            and counts['accepted'] + counts['rejected'] == counts['tested']
            and counts['queued'] <= counts['accepted'])
        compared = fields
        if view == 'secondary':
            extra = ('decisions', 'queue_fields', 'merge_associations', 'merge_primary',
                     'merge_secondary', 'decision_order')
            streams = counts.get('streams', ())
            matches['secondary_decisions'] = (
                matches[view + '_before_nodes']
                and all(counts.get(k, -1) >= 0 for k in extra)
                and counts['decisions'] == counts['queries'] == counts['tested'] + counts['merged']
                and counts['queue_fields'] == 4 * counts['queued']
                and all(counts[k] <= counts['merged'] for k in extra[2:5])
                and bool(streams) and all(len(row) == 3 and min(row) >= 0 for row in streams)
                and [sum(col) for col in zip(*streams)] ==
                    [counts.get(k, -1) for k in ('queries', 'order', 'decision_order')])
            compared += extra + ('streams',)
        if paired:
            expected = serial.get(view, {})
            matches[view + '_order'] = all(k in counts and counts[k] == expected.get(k) for k in compared)
    return matches


def ordered_visibility_evidence(control, actual, case):
    """Reconcile the display, full-datum and pass counters independently of pose scheduling."""
    views = ('main', 'light', 'secondary')
    per_view = ('queries', 'tested', 'rejected', 'merged', 'queued')
    ordered = ('displays', 'cameras', 'censuses', 'locations', 'memberships', 'visits', 'decisions',
               'queued', 'order', 'membership_order', 'changes', 'moving', 'point_crossings', 'cross_main',
               'cross_secondary', 'cross_both', 'split', 'main_to_secondary')
    ordered += tuple(view + '_' + field for view in views for field in (*per_view, 'order'))
    groups = ('direct', 'attached', 'independent', 'unclassified')
    local = ('rows', 'early', 'anchored', 'relocations', 'rebuilds', 'matrices', 'late_placement',
             'requests', 'builds', 'pose_order', 'walk_requests', 'walk_builds', 'untested',
             'after_reject', 'after_reject_builds', 'unexplained_reject', 'invalid', 'outside_membership',
             'split_fresh', 'split_requests', 'split_builds', *groups, *(k + '_builds' for k in groups))

    def counts(row, fields):
        return all(type(row.get(k)) is int and 0 <= row[k] < 1 << 64 for k in fields)

    def owner(witness):
        return 0 <= witness.get('owner', -1) < 0xffffffff and witness['owner'] & 65535 < 2048

    def crossing(witness, total):
        if not total['point_crossings']:
            return not witness
        coordinates = [f'{prefix}_{i}' for i in range(3) for prefix in ('old', 'new')]
        fields = ('owner', 'before', 'after', 'from_tick', 'to_tick', 'from', 'to', 'added', 'removed',
                  'old_tests', 'tests', *coordinates)
        if not counts(witness, fields) or not owner(witness):
            return False
        for prefix in ('old_', ''):
            for view, bit in (('main', 1), ('secondary', 4)):
                key = prefix + view + '_'
                if not counts(witness, (key + k for k in ('query', 'camera', 'cluster', 'verdict'))):
                    return False
                if witness[prefix + 'tests'] & bit:
                    if not (witness[key + 'query'] > 0 and witness[key + 'camera'] < case.players
                            and witness[key + 'cluster'] < 512 and witness[key + 'verdict'] in (1, 2)):
                        return False
                elif (witness[key + 'query'] or witness[key + 'verdict'] or witness[key + 'cluster'] != 65535):
                    return False
        tests = witness['old_tests'] | witness['tests']
        return (1 <= witness['before'] == witness['after'] - 1 < case.displays
                and witness['from_tick'] <= witness['to_tick'] <= case.tick
                and witness['from'] != witness['to'] and max(witness['from'], witness['to']) < 512
                and all(witness[k] < 512 or witness[k] == 65535 for k in ('added', 'removed'))
                and tests <= 7 and (not total['cross_both'] or tests & 5 == 5)
                and all(witness[k] < 1 << 32 and witness[k] & 0x7fffffff < 0x7f800000 for k in coordinates)
                and any(witness[f'old_{i}'] != witness[f'new_{i}']
                        and (witness[f'old_{i}'] | witness[f'new_{i}']) & 0x7fffffff for i in range(3)))

    def cameras(witness, total):
        if not total['split']:
            return not witness
        markers = ('reject', 'admit', 'request', 'build')
        fields = ('owner', 'display', 'tick', 'consumer',
                  *(name + suffix for name in markers for suffix in ('', '_query', '_camera', '_cluster')))
        if not counts(witness, fields) or not owner(witness):
            return False
        return (1 <= witness['display'] <= case.displays and witness['tick'] <= case.tick
                and 0 < witness['reject'] < witness['admit']
                and 0 < witness['reject_query'] < witness['admit_query']
                and 0 <= witness['reject_camera'] < witness['admit_camera'] < case.players
                and max(witness['reject_cluster'], witness['admit_cluster']) < 512
                and (not total['split_fresh'] or not witness['request'] or witness['request'] > witness['admit'])
                and (not total['split_requests'] or witness['request'] > witness['admit'])
                and (not total['split_builds'] or witness['build'] > witness['request'] > witness['admit']))

    def complete(run, candidate):
        p = run.get('visibility_proof', {})
        if not counts(p, (*ordered, *local)):
            return False
        poses, placement = run['publication'], run['render_fields']
        return (p['displays'] == p['censuses'] == case.displays
                and p['main_queries'] == p['cameras'] == case.displays * case.players
                and p['locations'] >= p['displays'] and p['memberships'] > 0
                and p['invalid'] == p['outside_membership'] == p['late_placement'] == 0
                and p['walk_requests'] == p['walk_builds'] == p['unexplained_reject'] == 0
                and all(p[view + '_' + k] == run['visibility'][view].get(k, 0)
                        for k in per_view for view in views)
                and p['visits'] == p['decisions'] == sum(p[v + '_tested'] + p[v + '_merged'] for v in views)
                and p['queued'] == sum(p[v + '_queued'] for v in views)
                and p['moving'] <= p['changes'] <= p['locations']
                and p['cross_both'] <= min(p['cross_main'], p['cross_secondary'])
                and p['cross_main'] + p['cross_secondary'] - p['cross_both'] <= p['point_crossings'] <= p['locations']
                and p['split_builds'] <= p['split_requests'] <= p['split_fresh'] <= p['split'] <= p['main_queued']
                and p['main_to_secondary'] <= p['secondary_queued']
                and crossing(run.get('visibility_crossing', {}), p)
                and cameras(run.get('visibility_cameras', {}), p)
                and all(p[k] == placement.get('display_' + k) for k in ('relocations', 'rebuilds', 'matrices'))
                and p['rows'] == poses.get('sealed_rows') and p['early'] == poses.get('eager_hierarchies')
                and p['anchored'] == poses.get('sealed_anchors')
                and p['requests'] == poses.get('sealed_resolved') == sum(p[k] for k in groups)
                and p['builds'] == sum(p[k + '_builds'] for k in groups)
                and p['builds'] <= poses.get('sealed_interpolated', -1) <= p['builds'] + p['anchored']
                and (not candidate or p['early'] == p['anchored'] == 0)
                and p['untested'] <= p['requests'] <= p['rows']
                and p['after_reject_builds'] <= p['after_reject'] <= p['requests'])

    expected, observed = control.get('visibility_proof', {}), actual.get('visibility_proof', {})
    return {'serial_visibility_proof': complete(control, False),
            'isolated_visibility_proof': complete(actual, True),
            'visibility_query_order': all(k in observed and observed[k] == expected.get(k) for k in ordered),
            'visibility_boundary': actual.get('visibility_crossing') == control.get('visibility_crossing')}


def visibility_coverage(cases):
    """A route can have no secondary cameras. Require positive witnesses across the full suite."""
    totals = {k: sum(row['runs'][1].get('visibility_proof', {}).get(k, 0) for row in cases.values())
              for k in ('cross_main', 'cross_secondary', 'cross_both', 'moving', 'point_crossings',
                        'main_to_secondary', 'split', 'split_fresh', 'split_requests', 'split_builds',
                        'main_rejected', 'light_rejected', 'secondary_rejected', 'attached', 'independent')}
    complete = set(CASES) <= set(cases)
    required = ('cross_main', 'split_fresh', 'main_rejected', 'light_rejected', 'secondary_rejected',
                'attached', 'independent')
    missing = [k for k in required if not totals[k]]
    return dict(totals=totals, full_suite=complete, missing=missing, passed=not complete or not missing)


def rejected_pose_evidence(poses, players=1):
    """Check first-decision consumers separately from independent vehicle draws."""
    # A body required by an earlier local view can precede its first
    # world-queue decision. No other consumer may prebuild a pose.
    prior = ('other', 'models', 'commands', 'shadows', 'forced', 'collector',
             'retained', 'vehicle', 'weapon', 'corpse', 'secondary')
    return (0 <= poses.get('all_prior_requests', -1) == poses.get('prior_body') < players
            and all(poses.get('prior_' + key) == 0 for key in prior)
            and poses.get('prior_requests') == poses.get('rejected_eager') == poses.get('rejected_anchored') == 0
            and 0 <= poses.get('rejected_builds', -1) <= poses.get('rejected_requests', -1)
            <= poses.get('rejected_rows', -1) <= poses.get('tested_rows', -1) <= poses.get('sealed_rows', -1)
            and poses.get('rejected_requests') == poses.get('fallback_draws') == poses.get('rejected_vehicle')
            and poses.get('rejected_builds') == poses.get('fallback_interpolated')
            == poses.get('rejected_vehicle_builds'))


def pair_returns(path):
    """Read the 2F8994 record from the disposable accounting executable."""
    import struct
    data = path.read_bytes() if path.exists() else b''
    row = struct.Struct('<12I')
    if len(data) % row.size:
        raise ValueError('Truncated 2F8994 return evidence')
    records = []
    direct = 0
    for typed, top, sp, result, pc, *slots in row.iter_unpack(data):
        if typed not in (0, 1) or not top or sp != top or pc != 0x2f8994 or slots[-1] > 255:
            raise ValueError('Invalid 2F8994 continuation')
        direct += typed
        records.append((top, sp, result, pc, *slots))
    return dict(calls=len(records), direct=direct, bytes_per_call=29,
                sha256=hashlib.sha256(data).hexdigest()), records


def compare_pair_returns(folder, control, actual):
    # The result slots include the five arguments after 30E930 has
    # repurposed them. Compare actual bytes, including the one-byte
    # work-field residue, in caller order before deleting the files.
    rows = []
    for run in (control, actual):
        receipt, stream = pair_returns(folder / run['role'] / 'pair-returns.bin')
        run['pair_returns'] = receipt
        rows.append(stream)
    first, second = rows
    equal = first == second
    if not equal:
        actual['pair_returns']['first_difference'] = next(
            (i for i, (a, b) in enumerate(zip(first, second)) if a != b), min(len(first), len(second)))
    typed = actual['pair_simplex']
    return dict(pair_caller_count=(control['pair_returns']['direct'] == 0
                                  and actual['pair_returns']['direct'] == typed.get('calls', 0)
                                  and len(second) == sum(typed.get(k, 0) for k in ('calls', 'inputs', 'policy'))
                                  and len(first) == len(second)),
                pair_caller_bytes=equal)


def transfer_totals(loop):
    """Reconcile each dispatcher visit with its innermost stack observations."""
    from collections import Counter
    from native_execution_report import observe_stack, stack_report, SCALAR_FIELDS
    required = loop.get('required_calls', {})
    rows = required.get('rows', [])
    if (required.get('fields') != ['site', 'target', 'tail', 'entries'] or not rows
            or loop.get('stack_accesses', {}).get('fields') != SCALAR_FIELDS or 'stack_operands' not in loop):
        raise ValueError('Missing detailed dispatcher evidence')
    sites = Counter({tuple(r[:3]): r[3] for r in rows})
    if len(sites) != len(rows) or sum(sites.values()) != required.get('entries'):
        raise ValueError('Duplicate or incomplete dispatcher evidence')
    summary = dict(totals=Counter())
    observe_stack(loop, sites, summary)
    totals = stack_report(sites, summary)['stack_accesses']['totals']
    if totals['unmeasured'] or totals['measured'] != required['entries']:
        raise ValueError('Unmeasured dispatcher visits')
    return dict(totals, sites=len(sites))


def execution_evidence(path, *, loop=False):
    """Check lifetime phase marks and, when requested, all threads in the joined loop."""
    from native_execution_report import analyze, frame_loop
    if not path.is_file():
        raise ValueError('Missing execution report. Build the candidate with HALO2_NATIVE_EXECUTION_ACCOUNTING=ON')
    raw = json.loads(path.read_text())
    # Keep every translated owner so a frequent callback cannot hide a
    # rarer fallback in the same phase. The standalone summary remains short.
    report = analyze(raw, phase_limit=None)
    phases = report.get('frame_phases', {})
    expected = {'command', 'display', 'effects', 'placement', 'update', 'move', 'late'}
    if set(phases) != expected or raw.get('active_scopes') != 0:
        raise ValueError('Incomplete or non-quiescent frame measurement')
    for phase in phases.values():
        # Hash-qualified service observations are retained in the raw
        # totals. The service callback itself is compiled native code.
        phase['translated_statements'] = (
            phase['totals']['literal_statements']
            - phase['native_service_observations'].get('literal_statements', 0))
    measured = sum(phase['totals']['literal_statements'] for phase in phases.values())
    lifetime_passed = all(phase['totals']['entries'] > 0 and phase['literal_rows'] == 0
                          and phase['translated_statements'] == 0 for phase in phases.values())
    result = dict(phases=phases, phases_scope='instrumented phase marks over the process lifetime',
                  lifetime_phases_passed=lifetime_passed, native_closure_proved=False,
                  process_totals=report['totals'],
                  outside_phases=report['totals']['literal_statements'] - measured,
                  report_sha256=parity.file_sha256(path), passed=lifetime_passed)
    if loop:
        begin, end = (path.with_name(f'execution-{side}.json') for side in ('begin', 'end'))
        if not begin.is_file() or not end.is_file():
            raise ValueError('Missing joined execution snapshots around the local frame loop')
        interval = frame_loop(json.loads(begin.read_text()), json.loads(end.read_text()), raw)
        interval['boundary_sha256'] = [parity.file_sha256(p) for p in (begin, end)]
        interval['passed'] = (set(interval['active_phases']) == expected
                              and interval['translated_statements'] == 0)
        result['frame_loop'] = interval
        result['passed'] &= interval['passed']
    return result


def run_case(runtime, maps, case, role, folder, display, *, require_independent=False,
             require_native_frame=False, finish_order=None, on_demand_poses=False, require_native_execution=False,
             late_placement_matrices=False, cull_vehicle_attachments=False, verify_visibility=False,
             inspect_pair_returns=False, reference_cache_clock=False):
    bank = folder / f'{role}.banks'
    env = {
        'HALO2_PSTENCIL_CAPTURE_PRESENT_MODE': 'immediate',
        'HALO2_COMMAND_BANKS_PATH': str(bank),
        'HALO2_COMMAND_BANKS_TRACE_SHADOW': '1',
        'HALO2_COMMAND_BANKS_TRACE_TRANSPARENT': '1',
        'HALO2_NATIVE_COMMAND_SITE_STATS': '1',
        'HALO2_NATIVE_LIGHT_COMMANDS_STATS': '1',
        'HALO2_LOCAL_PUBLICATION_STATS': '1',
        'HALO2_LOCAL_STATE_DIGEST': '1',
        'HALO2_REFERENCE_RENDER_SAMPLES': str(case.samples),
        'HALO2_TEST_QUEUED_PRESENT': '1',
        'HALO2_TEST_QUERY_POLL': '1',
        'SDL_AUDIODRIVER': 'dummy',
        'SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT': '0x0000/0x0000',
        'SDL_WINDOW_NO_ACTIVATION_WHEN_SHOWN': '1',
        'SDL_WINDOW_ACTIVATE_WHEN_SHOWN': '0',
        'SDL_WINDOW_ACTIVATE_WHEN_RAISED': '0',
        'XDG_CACHE_HOME': str(folder / 'cache'),
        'XDG_STATE_HOME': str(folder / 'state'),
    }
    if reference_cache_clock:
        env['HALO2_REFERENCE_FRAME_CACHE_CLOCK'] = '1'
    # Verification samples every row and would hide work saved by culling.
    if not on_demand_poses:
        env['HALO2_VERIFY_LOCAL_PUBLICATION'] = '1'
    if verify_visibility:
        env['HALO2_RENDER_VISIBILITY_PROOF'] = '1'
        if require_native_frame and role == 'isolated':
            env['HALO2_VERIFY_FRAME_WORLD_EFFECTS'] = '1'
    if late_placement_matrices and role == 'isolated':
        env['HALO2_LATE_PLACEMENT_MATRICES'] = '1'
    if cull_vehicle_attachments and role == 'isolated':
        env['HALO2_CULL_VEHICLE_ATTACHMENTS'] = '1'
    if case.capture_sample > 1:
        env['HALO2_REFERENCE_CAPTURE_SAMPLE'] = str(case.capture_sample)
    if case.sound:
        env['HALO2_REFERENCE_AUDIO_UNIX_SECONDS'] = CLOCK
    if require_independent and case.verify_deferred:
        # All three endpoint captures exercise BF640 completion. Keep their
        # original draw controls while measuring both command-side handoffs.
        env['HALO2_VERIFY_LOCAL_PRESENTATION_WORLD'] = '1'
        env['HALO2_VERIFY_LOCAL_DEFERRED_NODES'] = '1'
    if case.verify:
        for check in ('LOCAL_PRESENTATION_WORLD', 'SCENE_VERTEX_STREAM',
                      'DYNAMIC_OBJECT_POSE_CACHE', 'OBJECT_VIEW_REUSE',
                      'GPU_FIRST_PERSON_INPUTS', 'SKIN_ADMISSION'):
            env['HALO2_VERIFY_' + check] = '1'
    if role == 'serial':
        env[CONTROL] = '1'
        if require_native_frame:
            for switch in ('NATIVE_FRAME_TICK', 'DIRECT_MODEL_UNITS', 'RENDER_FIELDS', 'OBJECT_ADMISSION_COPY',
                           'FULL_PARENT_PALETTE', 'FRAMED_PALETTES', 'INLINE_CAMERA_JOBS',
                           'INLINE_WORLD_JOBS', 'COMMAND_PALETTES', 'PRESENTED_PLACEMENT', 'COLLECTION_EXCHANGE',
                           'SLIDE_CONTACTS', 'MACHINE_PALETTES', 'MOVE_11ECE0', 'MOVE_UNIT', 'MOVE_QUERIES',
                           'FRAME_ANIMATION', 'MOVE_SERVICES', 'LENS_FRAME_SETUP', 'LENS_FRAME_DEVICE',
                           'LENS_FRAME_PROJECTION', 'LENS_FRAME_DRAW', 'MOTION_BASIS', 'UPDATE_AXES',
                           'FRAME_ANIMATION_QUERIES', 'UPDATE_QUERIES', 'VEHICLE_POSES', 'PLATFORM_MOTION',
                           'WORLD_COMMAND', 'LENS_FRAME_TEXTURE', 'SHADOW_FRAME_TABLE', 'SHADOW_VIEW_SETUP',
                           'SHADOW_OBJECT_CALL', 'DISPLAY_RESOURCES',
                           'UPDATE_VARIANTS', 'MOVE_CONTACTS', 'DISPLAY_CACHE', 'UPDATE_SUPPORT',
                           'VEHICLE_CONTACT_UPDATES', 'VEHICLE_FUNCTION_VALUES', 'FRAME_PLAYER_COMMANDS',
                           'PLATFORM_SUPPORT', 'VEHICLE_COMMAND', 'UPDATE_MOTION', 'FRAME_MULTIPLAYER_TICK',
                           'OBJECT_CONTACT', 'FRAME_MARKERS', 'FRAME_MULTIPLAYER_RULES', 'UPDATE_COMMON',
                           'EFFECT_RUNTIME', 'FRAME_EFFECT_RESET', 'FRAME_CONTROL_PROJECTION',
                           'FRAME_WORLD_QUERIES', 'FRAME_WORLD_UPDATE', 'FRAME_TRIGGER',
                           'FRAME_EFFECT_CREATION', 'FRAME_EFFECT_REQUESTS', 'FRAME_BITMAP',
                           'FRAME_OBJECT_FIELDS', 'FRAME_PREDICTION', 'FRAME_WORLD_CONTACTS',
                           'FRAME_MAP_SUPPORT', 'FRAME_DAMAGE', 'FRAME_SEARCH', 'FRAME_STORES',
                           'PARTICLE_CURVE_FIELDS', 'PARTICLE_MATERIAL_OWNERS', 'PENDING_NODE_EXTENTS',
                           'BSP_SPHERE_VARIANTS',
                           'FRAME_DECALS', 'FRAME_CALLBACKS', 'FRAME_WORLD_FACTORY', 'FRAME_WORLD_SETUP',
                           'FRAME_NODE_CHAIN', 'FRAME_IMPACT', 'INLINE_SAMPLE', 'INLINE_LIGHT_JOBS',
                           'INLINE_SHADOW_JOBS', 'INLINE_UNIT_SKINS', 'COLLECTOR_COPIES',
                           'FRAME_ITERATOR', 'FRAME_DESCRIPTOR_NODES', 'FRAME_GATHER',
                           'FRAME_DEFINITION', 'FRAME_RESOURCE_QUERY', 'FRAME_SLOTS', 'FRAME_PLAYER_WALK',
                           'FRAME_CODEC_SETUP', 'FRAME_CODEC_SAMPLING', 'INLINE_DEPTH_MATERIALS',
                           'PLACEMENT_PORTALS', 'PLACEMENT_PORTAL_BOUNDS', 'BITMAP_STAMPS',
                           'VEHICLE_FLIGHT', 'FRAME_VOLUMES', 'FRAME_CONTRAIL', 'VECTOR3_NORMALIZE',
                           'FRAME_LIFT', 'FRAME_PAIR_CACHE', 'FRAME_SIMPLEX',
                           'FRAME_PAIR_TRANSFORMS', 'FRAME_ATTACHMENTS', 'FRAME_ATTACHMENT_LENS',
                           'FRAME_EFFECT_FIELDS', 'FRAME_EFFECT_BASIS_FIELDS',
                           'FRAME_RESOURCE_SCAN', 'FRAME_LIGHT_RECONNECT',
                           'FRAME_NODE_REBUILD',
                           'FRAME_PAIR_SIMPLEX', 'FRAME_EFFECT_LOCATION_FIELDS', 'FRAME_OBJECT_SOUND',
                           'FRAME_COLLECTION_ARGUMENTS', 'FRAME_OBJECT_MARKER', 'MOTION_POSITION',
                           'BODY_ISLAND_TRANSFER', 'FRAME_BODY_SNAPSHOT', 'FRAME_MOPP_RAY', 'FRAME_SPHERE_BOUNDS',
                           'FRAME_BODY_ROTATION', 'FRAME_PHANTOM_VELOCITY', 'FRAME_PHANTOM_CHANNELS',
                           'FRAME_UPDATE_CALLS', 'FRAME_INVERSE', 'FRAME_BODY_QUERY',
                           'FRAME_COMPONENT_FRAME', 'DYNAMIC_CPU_STREAM',
                           'FRAME_SURFACE_POLYGONS', 'MODEL_SUBMISSION_DEFAULTS',
                           'FRAME_PARTICLE_DIRECTION', 'FRAME_COMPONENT_ISLAND',
                           'MODEL_SECTION_STORES', 'FRAME_CHANNEL_SEEK', 'FRAME_RECORD_VIEWS',
                           'FRAME_EFFECT_BASIS', 'FRAME_WORLD_EFFECTS',
                           'FRAME_VEHICLE_CALLS', 'FRAME_EFFECT_PARTS_TRANSFER', 'FRAME_EFFECT_BODY_TRANSFER',
                           'FRAME_EFFECT_SCALAR_TRANSFER', 'FRAME_CONTRAIL_SCALAR_TRANSFER',
                           'MARKED_SUBMISSION',
                           'FRAME_WELD', 'MOVE_NODES', 'NODE_FRAME_STORAGE', 'FRAME_EFFECT_UPDATE',
                           'FRAME_EFFECT_SYSTEMS', 'FRAME_CAMERA_PRODUCT', 'FRAME_ATTACHMENT_MARKER',
                           'FRAME_PARTICLE_RAY', 'FRAME_NODE_CALLERS', 'FRAME_OBJECT_AUDIO',
                           'FRAME_LIGHTMAP_RAY', 'FRAME_AUDIO_EMITTERS', 'FRAME_EVENT_TRANSFER',
                           'FRAME_AGENT_PAIR', 'FRAME_ITERATOR_TRANSFER', 'FRAME_ATTACHMENT_PRODUCT',
                           'FRAME_ATTACHMENT_RESETS', 'FRAME_RECORD_STEP',
                           'FRAME_HULL_SUPPORT',
                           'FRAME_ORIENTATION', 'FRAME_KIND_SLOT',
                           'FRAME_MACHINE_PROPERTY', 'FRAME_CONVEX_BOUNDS',
                           'FRAME_STEERING_POWER', 'FRAME_MARKER_ROTATION', 'FRAME_AUDIO_MARKERS',
                           'FRAME_FIRST_PERSON_MODELS', 'FRAME_VIEW_MODELS', 'AUDIO_PARENT_FP', 'VIEW_SECTION_BINDINGS',
                           'FRAME_DAMAGE_MARKER', 'FRAME_GAMEPLAY_RAY',
                           'FRAME_CAMERA_AIM', 'FRAME_CAMERA_BASIS', 'FRAME_SPHERE_FLOOD', 'PLACEMENT_CHAIN_MATH',
                           'MATERIAL_BANK_WRITES', 'SHADOW_REJECTION_FP', 'SHADOW_REJECTION_STACK',
                           'FRAME_BOUND_SWEEP',
                           'FRAME_BOUND_RESERVE', 'FRAME_BOUND_RELEASE', 'FRAME_BOUND_COMPOSE', 'FRAME_FIXED_QUERIES',
                           'FRAME_CONTACT_MATERIAL', 'FRAME_MOTION_VECTOR', 'FRAME_MOTION_CENTER',
                           'FRAME_ACCELERATION',
                           'FRAME_MOTION_ANGLE',
                           'FRAME_LENS_PASS', 'FRAME_FADE_CONVERSION',
                           'FRAME_INTEGER_QUERIES', 'FRAME_INSTANCE_QUERY', 'FRAME_COLLECTION_INSTANCE',
                           'FRAME_EFFECT_DATUM',
                           'FRAME_BODY_MATRIX',
                           'FRAME_CAST_CONTROLS', 'FRAME_HUD_RESERVE', 'FRAME_EMITTER_BASIS',
                           'FRAME_LOOP_ROOT', 'FRAME_AUDIO_ROOT', 'FRAME_AUDIO_DISTANCE',
                           'FRAME_AUDIO_SCALAR_TRANSFER', 'FRAME_QUERY_RAY',
                           'TYPE_UPDATE_OBJECTS', 'FRAME_VEHICLE_CONTACT', 'FRAME_WHEEL_LOOKUP', 'FRAME_WHEEL_MEMBER',
                           'FRAME_CONTACT_KEY',
                           'FRAME_MOVING_CONTACT_KEY',
                           'FRAME_WHEEL_CHILDREN', 'FRAME_WHEEL_DISTANCE', 'FRAME_CURVE_REMAINDER', 'FRAME_WHEEL_CURVE',
                           'PLACEMENT_RECONNECT', 'DEFERRED_NODE_CHAINS', 'DEFERRED_RENDER_ROWS',
                           'PRESENTED_LOCATION', 'SHADOW_OBJECT_RUN', 'SHADOW_OBJECT_FIELDS',
                           'VEHICLE_SECTION_SKIN', 'VEHICLE_SECTION_DEFORMATION',
                           'MOTION_SENSOR_MASK', 'MODEL_SCALAR_STORES', 'MODEL_CACHE_LINKS', 'RENDER_OBJECT_ROWS',
                           'FRAME_SWARM_INPUTS', 'INLINE_BITMAP_STAMPS', 'DRAW_FIELD_READS',
                           'MAIN_CULL_WORK',
                           'FRAME_FACING_BASIS', 'COLLECTION_INPUTS', 'FRAME_PLAYER_SPHERE',
                           'FRAME_EFFECT_TRANSFER', 'FRAME_GEOMETRY_READ', 'FRAME_GEOMETRY_INPUTS',
                           'FRAME_FIRST_PERSON',
                           'FRAME_OBJECT_LEAVES',
                           'FRAME_EFFECT_VECTOR_TRANSFER',
                           'FRAME_ATTACHMENT_SCALE',
                           'FRAME_CAMERA_INPUTS', 'FRAME_LOCAL_SHAPE_TYPES',
                           'FRAME_ATTACHMENT_INPUTS',
                           'FRAME_MOVING_SHAPE_TYPES',
                           'FRAME_LIGHT_MODEL',
                           'OBJECT_FUNCTION_DISPATCH',
                           'FRAME_PARTICLE_ROOT',
                           'FRAME_WAKE', 'COMMAND_FIELDS',
                           'FRAME_ITEM_DETACH', 'FRAME_DAMAGE_FIELDS', 'FRAME_DAMAGE_OBJECT',
                           'FRAME_FIRING', 'NODE_PRECLAIM',
                           'COLLECTION_SEGMENTS', 'COLLECTION_MOPP', 'MOPP_CHILDREN', 'COLLECTION_SIMPLEX',
                           'FRAME_DAMAGE',
                           'LOCAL_OBJECT_HEADERS', 'SCENE_NODE_ENDPOINTS', 'GLOW_NODES',
                           'DIRECT_PLACEMENT_MATRICES', 'LATE_PLACEMENT_MATRICES',
                           'AUDIO_PORTAL_OUTPUT', 'AUTHORED_TRANSITION',
                           'ORDERED_MODEL_LIGHTS', 'VEHICLE_ATTACHMENTS', 'PRESENTED_TRANSFORM',
                           'FRAME_BOUNDS', 'FRAME_CODEC_ROTATIONS', 'PARTICLE_BIRTH_OBSERVER',
                           'MOPP_RAY_SPLIT_BYTES', 'MOPP_RAY_KEY_COPY', 'NARROW_SCENE_FIELDS',
                           'INLINE_SCENE_CAMERAS', 'SCALAR_RENDER_RETIREMENT',
                           'FLOCK_PROPERTIES', 'MATRIX_INPUTS', 'INLINE_HUD_IMAGES',
                           'PLAYER_ANCESTRY_TRANSFER', 'INITIAL_NODE_CLAIMS', 'FRAME_MARKER_PRODUCT',
                           'FRAME_MARKER_LOOKUP', 'FRAME_MARKER_EMISSION', 'FRAME_MARKER_FIELDS',
                           'INDEXED_GATE_TRANSFER', 'OBJECT_SCALAR_TRANSFER',
                           'FRAME_WEAPON_DISPATCH', 'EAGER_PROP_SKINS', 'EAGER_SCENERY_SKINS',
                           'FRAME_DEFAULT_ORIENTATIONS', 'PLACEMENT_POINT_LEAF', 'INLINE_SCENE_PACKETS',
                           'INLINE_SCENE_SHADOWS', 'WORKER_BSP_JOB'):
                env['HALO2_REFERENCE_' + switch] = '1'
    elif finish_order:
        env['HALO2_TEST_LOCAL_FINISH_ORDER'] = finish_order
    if require_independent:
        env['HALO2_RECEIVER_TRANSFER_STATS'] = '1'
        env['HALO2_RENDER_VISIBILITY_STATS'] = '1'
        env['HALO2_NATIVE_FRAME_TICK_STATS'] = '1'
        env['HALO2_VEHICLE_SECTION_SKIN_STATS'] = '1'
        env['HALO2_DYNAMIC_OBJECT_POSE_DIAGNOSTICS'] = '1'
        if require_native_frame:
            env['HALO2_VERIFY_DYNAMIC_CPU_STREAM'] = '1'
        env['HALO2_MODEL_SCALAR_STORE_STATS'] = '1'
        env['HALO2_NATIVE_LENS_FRAME_STATS'] = '1'
        env['HALO2_NATIVE_COLLECTION_STATS'] = '1'
        if require_native_frame:
            # Profiling every dispatch forces BBD50 back through the shared
            # entry. Only the B95D0 placement row is used by this check.
            env['HALO2_LIVE_PLACEMENT_STATS'] = '1'
            env['HALO2_NATIVE_CULL_WALK_STATS'] = '1'
            env['HALO2_NATIVE_COMMAND_STORE_BATCH_STATS'] = '1'
            env['HALO2_NATIVE_COMMAND_EMIT_STATS'] = '1'
            env['HALO2_COMPLETED_BODY_FIELD_STATS'] = '1'
            env['HALO2_RENDER_NODE_INPUT_STATS'] = '1'
            env['HALO2_NATIVE_LIGHT_MATERIAL_STATS'] = '1'
    if require_native_execution:
        execution_dir = folder / role
        execution_dir.mkdir()
        if inspect_pair_returns:
            env['HALO2_NATIVE_PAIR_RETURNS'] = str(execution_dir / 'pair-returns.bin')
        env.update(HALO2_NATIVE_EXECUTION_REPORT=str(execution_dir / 'execution.json'), HALO2_NATIVE_EXECUTION_FRAMES='1',
                   HALO2_NATIVE_EXECUTION_EDGES='1', HALO2_NATIVE_EXECUTION_OPERANDS='1',
                   HALO2_NATIVE_EXECUTION_REGISTERS='1')
        env.update(HALO2_NATIVE_EXECUTION_LOOP_BEGIN=str(execution_dir / 'execution-begin.json'),
                   HALO2_NATIVE_EXECUTION_LOOP_END=str(execution_dir / 'execution-end.json'))
    if role == 'isolated' and require_independent:
        env['HALO2_RENDER_TIMINGS'] = str(folder / 'isolated-timings.tsv')
        env.update(HALO2_RENDER_NODE_INPUT_STATS='1', HALO2_NATIVE_SHADOW_VIEW_STATS='1',
                   HALO2_MODEL_LIGHTING_RETENTION_STATS='1')
    capture = parity.capture(
        runtime, role, case.players, case.tick, *case.fire, env, scratch=folder,
        map_name=case.map_name, maps=maps, size=SIZE, timeout_seconds=600,
        extra_arguments=('--hidden', '--mp-starting-weapon', '5'), display=display,
        render_fraction=case.phase, motion=True, mute=not case.sound)
    log = (folder / f'{role}.log').read_text(errors='replace')
    pixels = capture.pop('_payload', b'')
    states, audio = STATE.findall(log), AUDIO.findall(log)
    final = endpoint(log, case)
    world = counters(log, 'Local presentation world ')
    displays = case.displays
    checks = {
        'capture': capture['valid'],
        'endpoint': final is not None,
        'gameplay': [(int(step), int(tick)) for step, tick, _ in states] ==
                    [(n, n+1) for n in range(1, case.tick)],
        'audio': ([int(n) for n, _ in audio] ==
                  ([i*1600//case.samples for i in range(1, displays+1)] if case.sound else [])),
        'owner': (not world if role == 'serial' else (
            # Admission precedes command one. Every completed command schedules
            # one texture step, including the first, regardless of display rate.
            world.get('commands') == world.get('texture_steps') == case.tick - 1
            and all(world.get(k) == displays for k in (
                'displays', 'checks', 'feedback', 'finished', 'stamps', 'geometry_frames'))
            and world.get('observers') == world.get('weather_views') == displays * case.players)),
    }
    if role == 'isolated' and case.map_name == 'highplains':
        checks['predictions'] = world.get('geometry_predictions', 0) > 5
    if role == 'isolated' and case.map_name == 'backwash':
        checks['weather'] = world.get('weather_changes', 0) > 0
    if role == 'isolated' and case.verify_deferred:
        checks['deferred'] = world.get('deferred_nodes', 0) > 0
    if pixels:
        rgb = pixels.split(b'\n', 3)[3]
        checks['image'] = rgb != rgb[:3] * (len(rgb)//3)
    result = dict(role=role, checks=checks, world=world, endpoint=final, states=len(states), mixes=len(audio),
                  state_sha256=digest(states), audio_sha256=digest(audio) if audio else None,
                  image_sha256=capture.get('sha256'), script_sha256=parity.file_sha256(folder / f'{role}.tsv'),
                  gpu=next((s for s in log.splitlines() if s.startswith('Multiplayer GPU:')), None),
                  exit_code=capture.get('exit_code'), command=capture['command'], environment=env)
    if reference_cache_clock:
        clock = result['cache_clock'] = executor_totals(log, 'Replay texture clock: ')
        steps = clock.get('steps', 0)
        checks['cache_clock'] = (bool(final) and steps == final.get('tick') and
                                 0 < steps <= clock.get('reads', 0) <= 2 * steps)
    if require_native_execution:
        execution = execution_evidence(execution_dir / 'execution.json', loop=True)
        interval = execution['frame_loop']
        if 'dispatch_links' not in interval:
            raise ValueError('Missing dispatcher caller and child identities')
        if 'register_changes' not in interval:
            raise ValueError('Missing dispatcher register accounting')
        if 'lane_rows' not in interval['register_changes']:
            raise ValueError('Missing per-return register lane accounting')
        result['transfer_totals'] = transfer_totals(interval)
        if role == 'isolated':
            result['execution'] = execution
            checks['native_execution'] = execution['passed']
        else:
            # Turning off typed callers can restore translated dispatch
            # and remove phase marks. This is a measured negative control.
            result['serial_execution'] = {
                key: interval[key] for key in ('boundary_sha256', 'active_phases', 'translated_statements',
                                               'required_calls', 'stack_accesses', 'stack_operands', 'register_changes',
                                               'dispatch_links')}
            result['serial_execution']['report_sha256'] = execution['report_sha256']
            checks['serial_execution'] = {'command', 'display'} <= set(interval['active_phases'])
    if require_independent:
        if role == 'serial':
            result['publication'] = counters(log, 'Local render publication: ')
        result['object_phases'] = executor_totals(log, 'Native frame tick: ')
        result['frame_damage'] = executor_totals(log, 'Native frame damage: ')
        result['command_fields'] = command_field_counts(log)
        result['mopp_children'] = executor_totals(log, 'Native MOPP children: ')
        result['services'] = [
            dict(site=site, target=target, route=route, calls=int(calls))
            for site, target, route, calls in re.findall(
                r'Native frame service: site=([0-9a-f]+) target=([0-9a-f]+) '
                r'route=(direct|routed|callback) calls=(\d+)', log)]
        result['slide'] = executor_totals(log, 'Native slide contacts: ')
        result['motion_basis'] = executor_totals(log, 'Native motion basis: ')
        result['platform_motion'] = executor_totals(log, 'Native platform motion: ')
        result['platform_support'] = executor_totals(log, 'Native platform support: ')
        result['markers'] = executor_totals(log, 'Native frame markers: ')
        result['effect_reset'] = executor_totals(log, 'Native frame effect reset: ')
        result['effect_creation'] = executor_totals(log, 'Native frame effect creation: ')
        result['effect_requests'] = executor_totals(log, 'Native frame effect requests: ')
        result['bitmap'] = executor_totals(log, 'Native frame bitmap: ')
        result['trigger'] = executor_totals(log, 'Native frame trigger: ')
        result['record_search'] = executor_totals(log, 'Native record search: ')
        result['field_groups'] = executor_totals(log, 'Native field groups: ')
        result['particle_curves'] = executor_totals(log, 'Particle curve fields ')
        result['matrix_inputs'] = executor_totals(log, 'Native matrix inputs: ')
        result['player_ancestry'] = executor_totals(log, 'Native player ancestry: ')
        result['marker_groups'] = executor_totals(log, 'Native marker groups: ')
        result['marker_emission'] = executor_totals(log, 'Native marker emission: ')
        result['indexed_gate'] = executor_totals(log, 'Native indexed gate: ')
        result['pair_transforms'] = executor_totals(log, 'Native pair transforms: ')
        result['frame_attachments'] = executor_totals(log, 'Native frame attachments: ')
        result['attachment_lens'] = executor_totals(log, 'Native frame attachment lens: ')
        result['object_scalar'] = executor_totals(log, 'Native object scalar: ')
        result['light_scalar'] = executor_totals(log, 'Native light scalar: ')
        result['effect_event_fields'] = executor_totals(log, 'Native effect event fields: ')
        result['resource_scans'] = executor_totals(log, 'Native resource scans: ')
        result['light_reconnect'] = executor_totals(log, 'Native frame light reconnect: ')
        result['node_rebuild'] = executor_totals(log, 'Native node rebuild: ')
        result['effect_basis_fields'] = executor_totals(log, 'Native effect basis fields: ')
        result['pair_simplex'] = executor_totals(log, 'Native pair simplex: ')
        result['effect_location_fields'] = executor_totals(log, 'Native effect location fields: ')
        result['object_sound'] = executor_totals(log, 'Native frame object sound: ')
        result['collection_arguments'] = executor_totals(log, 'Native collection arguments: ')
        result['object_marker'] = executor_totals(log, 'Native frame object marker: ')
        result['motion_position'] = executor_totals(log, 'Native motion position: ')
        result['body_island'] = executor_totals(log, 'Native body island: ')
        result['body_snapshot'] = executor_totals(log, 'Native body snapshot: ')
        result['body_rotation'] = executor_totals(log, 'Native body rotation: ')
        result['phantom_velocity'] = executor_totals(log, 'Native phantom velocity: ')
        result['phantom_channels'] = executor_totals(log, 'Native phantom channels: ')
        result['component_frame'] = executor_totals(log, 'Native component frame: ')
        result['particle_direction'] = executor_totals(log, 'Native particle direction: ')
        result['component_island'] = executor_totals(log, 'Native component island: ')
        result['surface_polygons'] = executor_totals(log, 'Native frame surface polygons: ')
        result['submission_defaults'] = executor_totals(log, 'Model submission defaults: ')
        result['section_writes'] = executor_totals(log, 'Retained model sections ')
        result['mopp_ray_arguments'] = executor_totals(log, 'Native MOPP ray arguments: ')
        result['surface_filters'] = executor_totals(log, 'Native surface filters: ')
        result['mopp_programs'] = executor_totals(log, 'Native MOPP programs: ')
        result['frame_sphere_bounds'] = executor_totals(log, 'Native frame sphere bounds: ')
        result['bound_sweep'] = executor_totals(log, 'Native bound sweep: ')
        result['bound_reserve'] = executor_totals(log, 'Native bound reserve: ')
        result['bound_release'] = executor_totals(log, 'Native bound release: ')
        result['curve_remainder'] = executor_totals(log, 'Native curve remainder: ')
        result['bound_compose'] = executor_totals(log, 'Native bound compose: ')
        result['fixed_queries'] = executor_totals(log, 'Native frame fixed queries: ')
        result['contact_material'] = executor_totals(log, 'Native contact material: ')
        result['integer_queries'] = executor_totals(log, 'Native frame integer queries: ')
        result['instance_query'] = executor_totals(log, 'Native instance query: ')
        result['effect_datum_calls'] = executor_totals(log, 'Native effect datum calls: ')
        result['effect_vector'] = executor_totals(log, 'Native effect vector transfer: ')
        result['attachment_scale'] = executor_totals(log, 'Native attachment scale: ')
        result['first_person_camera_inputs'] = executor_totals(log, 'Native first person camera inputs: ')
        result['first_person_attachment_inputs'] = executor_totals(log, 'Native first person attachment inputs: ')
        result['local_shape_types'] = executor_totals(log, 'Native frame local shape types: ')
        result['moving_shape_types'] = executor_totals(log, 'Native frame moving shape types: ')
        result['light_model'] = executor_totals(log, 'Native light model view: ')
        result['function_rows'] = executor_totals(log, 'Object function rows: ')
        result['function_literals'] = executor_totals(log, 'Object function literals: ')
        result['particle_root'] = executor_totals(log, 'Native particle root ray: ')
        result['wake_tree'] = executor_totals(log, 'Native frame wake: ')
        result['item_detach'] = executor_totals(log, 'Native item detach: ')
        result['motion_vectors'] = executor_totals(log, 'Native motion vectors: ')
        result['frame_acceleration'] = executor_totals(log, 'Native frame acceleration: ')
        result['lens_plan'] = executor_totals(log, 'Native lens plan: ')
        result['fade_model'] = executor_totals(log, 'Fade conversion model: ')
        result['fade_shadow'] = executor_totals(log, 'Fade conversion shadow: ')
        result['damage_object'] = executor_totals(log, 'Native frame damage object: ')
        result['body_matrix'] = executor_totals(log, 'Native frame body matrix: ')
        result['cast_controls'] = executor_totals(log, 'Native cast controls: ')
        result['hud_reserve'] = executor_totals(log, 'Native frame HUD reserve: ')
        result['emitter_basis'] = executor_totals(log, 'Native frame emitter basis: ')
        result['loop_root'] = executor_totals(log, 'Native frame loop root: ')
        result['audio_root'] = executor_totals(log, 'Native frame audio root: ')
        result['audio_distance'] = executor_totals(log, 'Native frame audio distance: ')
        result['audio_scalar'] = executor_totals(log, 'Native frame audio scalar: ')
        result['wheel_contacts'] = executor_totals(log, 'Native wheel contacts: ')
        result['contact_key'] = executor_totals(log, 'Native frame contact key: ')
        result['type_objects'] = executor_totals(log, 'Native type objects: ')
        result['update_calls'] = executor_totals(log, 'Native update calls: ')
        result['frame_inverses'] = executor_totals(log, 'Native frame inverses: ')
        result['frame_body_queries'] = executor_totals(log, 'Native frame body queries: ')
        result['query_ray'] = executor_totals(log, 'Native sphere ray transfer: ')
        result['placement_disks'] = executor_totals(log, 'Placement portal disks: ')
        result['shadow_object_runs'] = executor_totals(log, 'Shadow object runs: ')
        result['presented_locations'] = executor_totals(log, 'Native presented locations: ')
        result['deferred_chains'] = executor_totals(log, 'Deferred node chains: ')
        result['dynamic_cpu'] = executor_totals(log, 'Dynamic CPU poses: ')
        result['dynamic_cpu_comparisons'] = dynamic_cpu_comparisons(log)
        for key, count in executor_totals(log, 'Dynamic CPU updates: ').items():
            result['dynamic_cpu']['updated_' + key] = count
        result['vehicle_section_skins'] = executor_totals(log, 'Vehicle section skins: ')
        result['vehicle_section_deformation'] = executor_totals(log, 'Vehicle section deformation: ')
        result['motion_sensor_masks'] = executor_totals(log, 'Native motion sensor masks: ')
        result['model_cache_links'] = executor_totals(log, 'Model cache links: ')
        result['render_object_rows'] = executor_totals(log, 'Native render object rows: ')
        result['model_main_stores'] = executor_totals(log, 'Model scalar stores main: ')
        result['model_light_stores'] = executor_totals(log, 'Model scalar stores light: ')
        result['swarm_inputs'] = executor_totals(log, 'Native swarm inputs: ')
        result['inline_bitmap_stamps'] = executor_totals(log, 'Native inline bitmap stamps: ')
        result['marked_submission'] = executor_totals(log, 'Native marked submission: ')
        result['weld_predicate'] = executor_totals(log, 'Native weld predicate: ')
        result['move_nodes'] = executor_totals(log, 'Native move nodes: ')
        result['node_storage'] = executor_totals(log, 'Native node storage: ')
        result['eager_node_storage'] = executor_totals(log, 'Native eager node storage: ')
        result['consumer_node_storage'] = executor_totals(log, 'Native consumer node storage: ')
        result['rebuild_storage'] = executor_totals(log, 'Native rebuild storage: ')
        result['effect_update'] = executor_totals(log, 'Native effect update: ')
        result['object_leaves'] = executor_totals(log, 'Native frame object leaves: ')
        result['effect_systems'] = executor_totals(log, 'Native effect systems: ')
        result['camera_product'] = executor_totals(log, 'Native frame camera product: ')
        result['attachment_product'] = executor_totals(log, 'Native frame attachment product: ')
        result['attachment_resets'] = executor_totals(log, 'Native frame attachment resets: ')
        result['record_steps'] = executor_totals(log, 'Native record step: ')
        result['hull_support'] = executor_totals(log, 'Native hull support: ')
        result['kind_slots'] = executor_totals(log, 'Native frame kind slots: ')
        result['orientation'] = executor_totals(log, 'Native frame orientation: ')
        result['machine_property'] = executor_totals(log, 'Native machine property: ')
        result['convex_bounds'] = executor_totals(log, 'Native convex bounds: ')
        result['agent_pairs'] = executor_totals(log, 'Native agent pairs: ')
        result['steering_power'] = executor_totals(log, 'Native steering power: ')
        result['damage_marker'] = executor_totals(log, 'Native frame damage marker: ')
        result['camera_aim'] = executor_totals(log, 'Native camera aim: ')
        result['aim_targets'] = executor_totals(log, 'Native aim targets: ')
        result['camera_basis'] = executor_totals(log, 'Native camera basis: ')
        result['sphere_flood'] = executor_totals(log, 'Native frame sphere flood: ')
        result['player_sphere'] = executor_totals(log, 'Native player sphere: ')
        result['facing_basis'] = executor_totals(log, 'Native facing basis: ')
        result['collection_update'] = executor_totals(log, 'Native collection update: ')
        result['gameplay_rays'] = executor_totals(log, 'Native gameplay rays: ')
        result['marker_rotation'] = executor_totals(log, 'Native frame marker rotation: ')
        result['first_person_models'] = executor_totals(log, 'Native first person models: ')
        result['view_model_roots'] = executor_totals(log, 'Native view model roots: ')
        result['channel_seeks'] = executor_totals(log, 'Native channel seeks: ')
        result['channel_positions'] = executor_totals(log, 'Native animation positions: ')
        result['record_views'] = executor_totals(log, 'Native frame record views: ')
        result['effect_basis_transfer'] = executor_totals(log, 'Native effect basis transfer: ')
        result['world_effect_locations'] = executor_totals(log, 'Native world effect locations: ')
        result['vehicle_calls'] = executor_totals(log, 'Native frame vehicle calls: ')
        result['effect_parts_transfer'] = executor_totals(log, 'Native effect parts transfer: ')
        result['effect_body_transfer'] = executor_totals(log, 'Native effect body transfer: ')
        result['effect_scalar_transfer'] = executor_totals(log, 'Native effect scalar transfer: ')
        result['contrail_scalar_transfer'] = executor_totals(log, 'Native contrail scalar transfer: ')
        result['marker_parents'] = executor_totals(log, 'Native frame marker parents: ')
        result['audio_markers'] = executor_totals(log, 'Native frame audio markers: ')
        result['portal_gain'] = executor_totals(log, 'Native frame portal gain: ')
        result['iterator_transfer'] = executor_totals(log, 'Native effect iterator transfer: ')
        result['attachment_marker'] = executor_totals(log, 'Native attachment marker: ')
        result['particle_rays'] = executor_totals(log, 'Native particle rays: ')
        result['lightmap_rays'] = executor_totals(log, 'Native lightmap rays: ')
        result['audio_emitters'] = executor_totals(log, 'Native frame audio emitters: ')
        result['event_transfer'] = executor_totals(log, 'Native effect event transfer: ')
        result['node_callers'] = executor_totals(log, 'Native node rebuild callers: ')
        result['object_audio'] = executor_totals(log, 'Native frame object audio: ')
        result['effect_transfer'] = executor_totals(log, 'Native effect transfer: ')
        result['geometry_inputs'] = executor_totals(log, 'Native geometry inputs: ')
        result['geometry_reads'] = executor_totals(log, 'Native geometry reads: ')
        result['first_person_callers'] = executor_totals(log, 'Native first person callers: ')
        result['simplex'] = executor_totals(log, 'Native simplex: ')
        result['collection_simplex'] = executor_totals(log, 'Native collection simplex: ')
        result['bsp_light_materials'] = executor_totals(log, 'BSP light materials: ')
        result['codec_sampling'] = {
            name: executor_totals(log, f'Native codec sampling: placement={flag} ')
            for flag, name in enumerate(('live', 'placement'))}
        result['collection_closest'] = executor_totals(log, 'native collection 2E4FE0 -> 2F8630 ')
        result['collection_polygon'] = executor_totals(log, 'native collection 1F5FE0 ')
        result['particle_materials'] = executor_totals(log, 'Particle material owners: ')
        result['node_chains'] = executor_totals(log, 'Native node chains: ')
        result['iterator'] = executor_totals(log, 'Native frame iterator: ')
        result['definitions'] = executor_totals(log, 'Native frame definitions: ')
        result['resource_query'] = executor_totals(log, 'Native resource query: ')
        result['frame_slots'] = executor_totals(log, 'Native frame slots: ')
        result['player_walk'] = executor_totals(log, 'Native player walk: ')
        result['weapon_frames'] = executor_totals(log, 'Native weapon frames: ')
        result['portal_output'] = executor_totals(log, 'Native portal output: ')
        result['presented_transforms'] = executor_totals(log, 'Native presented transforms: ')
        result['lift_state'] = executor_totals(log, 'Native lift state: ')
        result['prop_skins'] = executor_totals(log, 'Prop skin selection: ')
        result['scenery_skins'] = executor_totals(log, 'Scenery skin selection: ')
        result['cpu_lod'] = executor_totals(log, 'Deferred CPU LOD stats: ')
        result['bitmap_stamps'] = executor_totals(log, 'Native bitmap stamps: ')
        result['descriptor_nodes'] = executor_totals(log, 'Native descriptor nodes: ')
        result['descriptor_returns'] = executor_totals(log, 'Native descriptor returns: ')
        result['descriptor_typed_returns'] = executor_totals(log, 'Native descriptor typed returns: ')
        result['matrix_gather'] = executor_totals(log, 'Native matrix gather: ')
        result['rendered_outputs'] = executor_totals(log, 'Rendered WORLD outputs: ')
        result['display_cache'] = executor_totals(log, 'Native display cache: ')
        result['lens_draw'] = executor_totals(log, 'Native lens draw: ')
        result['machine_palettes'] = executor_totals(log, 'Machine legacy palettes: ')
        result['collection'] = executor_totals(log, 'native collection 304350 ')
        result['placement'] = executor_totals(log, 'Live dispatch entry=b95d0 ')
        result['model_units'] = executor_totals(log, 'Model unit transfers: ')
        result['receiver_transfers'] = receiver_transfers(log)
        result['shadow_fp'] = executor_totals(log, 'Shadow rejection x87: ')
        result['rejection_stack'] = executor_totals(log, 'Shadow rejection stack: ')
        result['cull_work'] = executor_totals(log, 'Native main cull work: ')
        result['render_fields'] = executor_totals(log, 'Presented field ownership: ')
        if case.verify or case.verify_deferred:
            result['cluster_visits'] = counters(log, 'Local BSP visits: ')
        if case.verify_deferred:
            result['deferred_reported'] = 'Local deferred nodes: ' in log
            result['deferred_nodes'] = counters(log, 'Local deferred nodes: ')
        result['completed_body_fields'] = executor_totals(log, 'Completed body fields ')
        result['visibility'] = {view: visibility_totals(log, view)
                                for view in ('main', 'light', 'secondary')}
        if verify_visibility:
            for name in ('proof', 'crossing', 'cameras'):
                result['visibility_' + name] = counters(log, f'Local visibility {name}: ')
    if role == 'isolated' and require_independent:
        result.update(executor_evidence(log, case, displays, checks, finish_order))
        if on_demand_poses:
            poses = result['publication']
            checks['on_demand'] = (poses.get('verified_world_poses') == 0
                                   and 0 < poses.get('sealed_resolved', 0) < poses.get('sealed_rows', 0)
                                   and 0 <= poses.get('sealed_interpolated', -1) <= poses.get('sealed_deferred', -1))
        if require_native_frame:
            units, fields = result['model_units'], result['render_fields']
            body = result['completed_body_fields']
            checks['completed_body_fields'] = (
                body.get('samples', 0) > 0 and body.get('journal') == body.get('published') == 0
                and 0 < body.get('pages', 0) <= body.get('writes', 0))
            jobs, poses = result['pipeline'], result['publication']
            checks['main_cull_work'] = cull_work_evidence(result['cull_work'], required=case == CASES['moving'])
            checks['shadow_fp'] = shadow_fp_evidence(result['receiver_transfers'], result['shadow_fp'])
            checks['shadow_view_setup'] = shadow_view_evidence(
                result['receiver_transfers'], case == CASES['moving'])
            checks['rejection_stack'] = rejection_stack_evidence(result['retained']['objects'],
                                                                  result['rejection_stack'])
            checks['shadow_object_calls'] = shadow_object_evidence(
                result['receiver_transfers'], result['retained']['objects'], case == CASES['moving'])
            sphere = result['bsp_light_materials']
            if sphere or case == CASES['moving']:
                checks['bsp_light_materials'] = (
                    0 <= sphere.get('diffuse_variants', -1) <= sphere.get('diffuse_builds', -1))
            checks.update(frame_transfer_checks(result))
            checks['command_fields'] = command_field_evidence(result['command_fields'], required=case == CASES['moving'])
            checks['node_storage_coverage'] = (
                result['node_storage'].get('initialized', 0) > 0
                and result['rebuild_storage'].get('initialized', 0) > 0
                and result['consumer_node_storage'].get('updates', 0) > 0
                and all(result['eager_node_storage'].get(k, 0) == 0
                        for k in ('matrices', 'bounds', 'rebuilds', 'consumers')))
            locations = result['world_effect_locations']
            if locations and role == 'isolated' and verify_visibility:
                checks['world_effect_replay'] = locations.get('verified', -1) == locations.get('direct', -2)
            if role == 'isolated' and case in (CASES['split'], CASES['three'], CASES['four']):
                checks['bare_hull_stages'] = all(result['simplex'].get(k, 0) > 0 for k in
                                                 ('hull_initialized', 'hull_first', 'hull_last_first'))
            if case.map_name == 'backwash':
                checks['direct_swarm_inputs'] = all(result['swarm_inputs'].get(k, 0) > 0
                                                    for k in ('swarm', 'particle'))
            if role == 'isolated' and case in (CASES['firing-split'], CASES['audio'],
                                                  CASES['audio-split'], CASES['weather']):
                checks['direct_audio_root'] = result['audio_root'].get('direct', 0) > 0
                checks['direct_audio_distance'] = all(result['audio_distance'].get(k, 0) > 0
                                                       for k in ('pan', 'gain', 'background'))
                checks['direct_audio_scalar'] = result['audio_scalar'].get('direct', 0) > 0
            if role == 'isolated' and case == Case(1, 380, 2, map_name='backwash', fire=(40, 56)):
                checks['direct_query_ray'] = all(result['query_ray'].get(k, 0) > 0 for k in
                                                 ('positive', 'negative', 'features', 'origins', 'directions'))
            if role == 'isolated' and case == CASES['coagulation']:
                checks['direct_wheel_members'] = result['wheel_contacts'].get('members', 0) > 0
            if role == 'isolated' and case == CASES['moving']:
                checks['direct_wheel_contacts'] = all(result['wheel_contacts'].get(k, 0) > 0 for k in
                                                       ('first', 'second', 'restored', 'empty', 'children',
                                                        'candidates', 'visits', 'child_inputs', 'child_stores'))
                checks['direct_wheel_distance'] = all(result['wheel_contacts'].get(k, 0) > 0
                                                       for k in ('distance_direct', 'distance_rows'))
                checks['direct_curve_remainder'] = all(result['curve_remainder'].get(k, 0) > 0
                                                        for k in ('transition', 'wheel'))
                checks['direct_lens_plan'] = result['lens_plan'].get('direct', 0) > 0
                checks['direct_action_hold'] = result['integer_queries'].get('hold', 0) > 0
                checks['direct_effect_datum'] = result['effect_datum_calls'].get('particles', 0) > 0
                checks['direct_fade'] = all(result[k].get('direct', 0) > 0 for k in ('fade_model', 'fade_shadow'))
                checks['direct_acceleration'] = result['frame_acceleration'].get('direct', 0) > 0
                channels = result['channel_positions']
                checks['direct_positions'] = (all(channels.get(k, 0) > 0 for k in ('positions', 'clamps', 'reuses'))
                                              and channels.get('faults') == 0)
                checks['direct_motion_center'] = result['motion_vectors'].get('center_direct', 0) > 0
                checks['direct_motion_angle'] = result['motion_vectors'].get('angle_direct', 0) > 0
                checks['direct_motion_vectors'] = all(result['motion_vectors'].get(k, 0) > 0 for k in
                                                       ('place_linear', 'place_angular',
                                                        'object_linear', 'object_angular'))
                checks['direct_bound_release'] = all(result['bound_release'].get(k, 0) > 0
                                                     for k in ('first', 'second'))
                checks['direct_update_calls'] = all(result['update_calls'].get(k, 0) > 0
                                                    for k in ('machines', 'devices', 'deaths', 'damage'))
                checks['direct_frame_inverses'] = all(result['frame_inverses'].get(k, 0) > 0
                                                      for k in ('components', 'targets', 'nodes', 'presented'))
                checks['direct_type_objects'] = all(result['type_objects'].get(k, 0) > 0 for k in
                                                     ('machines', 'deaths', 'devices'))
                checks['direct_contact_key'] = result['contact_key'].get('direct', 0) > 0
                checks['moving_contact_key'] = result['contact_key'].get('moving_direct', 0) > 0
                checks['direct_snapshots'] = result['body_snapshot'].get('stores', 0) > 0
                checks['direct_rotations'] = result['body_rotation'].get('stores', 0) > 0
                checks['direct_velocity'] = result['phantom_velocity'].get('direct', 0) > 0
                checks['direct_phantom_channels'] = all(result['phantom_channels'].get(k, 0) > 0
                                                        for k in ('linear', 'angular'))
                checks['direct_component_frame'] = all(result['component_frame'].get(k, 0) > 0
                                                       for k in ('single', 'multiple', 'presented'))
                checks['direct_directions'] = all(result['particle_direction'].get(k, 0) > 0
                                                  for k in ('animation', 'rotation'))
                checks['direct_component_islands'] = all(result['component_island'].get(k, 0) > 0
                                                         for k in ('tick', 'cluster'))
                checks['direct_polygons'] = all(result['surface_polygons'].get(k, 0) > 0
                                                for k in ('structures', 'instances'))
                checks['grouped_defaults'] = result['submission_defaults'].get('grouped', 0) > 0
                checks['direct_section_writes'] = result['section_writes'].get('window_requests', 0) > 0
                checks['direct_mopp_rays'] = all(result['mopp_ray_arguments'].get(k, 0) > 0
                                                  for k in ('shapes', 'collectors'))
                checks['direct_surface_filter'] = result['surface_filters'].get('reuses', 0) > 0
                checks['direct_attachment_resets'] = result['attachment_resets'].get('calls', 0) > 0
                checks['direct_record_steps'] = all(result['record_steps'].get(k, 0) > 0
                                                    for k in ('records', 'exhausted'))
                checks['direct_mopp_program'] = result['mopp_programs'].get('direct', 0) > 0
                checks['direct_sphere_bounds'] = result['frame_sphere_bounds'].get('calls', 0) > 0
                checks['direct_bound_sweep'] = result['bound_sweep'].get('direct', 0) > 0
                checks['direct_bound_reserve'] = all(result['bound_reserve'].get(k, 0) > 0
                                                     for k in ('first', 'second'))
                checks['direct_cast_controls'] = all(result['cast_controls'].get(k, 0) > 0
                                                     for k in ('mask', 'restore'))
                checks['dynamic_cpu_updates'] = result['dynamic_cpu'].get('updated_poses', 0) > 0
                checks['compact_section_skins'] = result['vehicle_section_skins'].get('poses', 0) > 0
                deform = result['vehicle_section_deformation']
                checks['partial_section_deformation'] = (
                    deform.get('deferred', 0) > 0 and deform.get('selected', 0) > 0
                    and deform['selected'] + deform.get('completed', 0) < deform.get('inputs', 0))
                checks['direct_sensor_mask'] = result['motion_sensor_masks'].get('direct', 0) > 0
                rows = result['render_object_rows']
                checks['direct_render_rows'] = (
                    rows.get('validated', 0) > rows.get('batches', 0) > 0 and rows.get('resolved', 0) > 0)
                checks['direct_model_cache_links'] = all(
                    result['model_cache_links'].get(key, 0) > 0 for key in ('checks', 'tables', 'stamps'))
                checks['direct_model_stores'] = sum(result[k].get('direct', 0)
                                                    for k in ('model_main_stores', 'model_light_stores')) > 0
                checks['direct_emitter_basis'] = all(result['emitter_basis'].get(k, 0) > 0 for k in ('euler', 'product'))
                checks['direct_placement_disks'] = result['placement_disks'].get('direct', 0) > 0
                checks['reused_presented_locations'] = result['presented_locations'].get('reused', 0) > 0
                checks['direct_deferred_chains'] = result['deferred_chains'].get('direct', 0) > 0
                checks['deferred_render_rows'] = result['deferred_chains'].get('claimed_nodes', 0) > 0
                checks['direct_moving_shape_types'] = all(result['moving_shape_types'].get(k, 0) > 0
                                                          for k in ('first', 'second'))
                for key in ('bound_compose', 'fixed_queries', 'integer_queries', 'instance_query', 'frame_body_queries',
                            'contact_material',
                            'body_matrix', 'hud_reserve', 'loop_root', 'item_detach', 'wake_tree', 'particle_root', 'light_model'):
                    checks['direct_' + key] = result[key].get('direct', 0) > 0
                instances = result['instance_query']
                checks['direct_island_instances'] = 0 < instances.get('collection', 0) < instances.get('direct', 0)
                checks['direct_collection_queries'] = result['collection_arguments'].get('queries', 0) > 0
                checks['direct_camera_aim'] = result['camera_aim'].get('direct', 0) > 0
                checks['shared_aim_targets'] = result['aim_targets'].get('shared', 0) > 0
                checks['direct_camera_basis'] = result['camera_basis'].get('direct', 0) > 0
                checks['direct_effect_vector'] = result['effect_vector'].get('direct', 0) > 0
                checks['direct_function_rows'] = result['function_rows'].get('indexed', 0) > 0
                checks['direct_function_literals'] = result['function_literals'].get('forwarded', 0) > 0
                checks['direct_attachment_scale'] = (
                    result['attachment_scale'].get('named', 0) > 0
                    and result['attachment_scale']['named'] == result['light_scalar'].get('calls'))
                checks['direct_attachment_inputs'] = all(result['first_person_attachment_inputs'].get(k, 0) > 0
                                                          for k in ('managers', 'weights'))
                checks['direct_camera_inputs'] = all(result['first_person_camera_inputs'].get(k, 0) > 0
                                                      for k in ('basis', 'inverse'))
                checks['direct_local_shape_types'] = all(result['local_shape_types'].get(k, 0) > 0
                                                          for k in ('collection', 'swept', 'type_23', 'type_24'))
                checks['direct_first_person_models'] = result['first_person_models'].get('direct', 0) > 0
                checks['direct_view_model_roots'] = result['view_model_roots'].get('direct', 0) > 0
                checks['direct_channel_seeks'] = result['channel_seeks'].get('resources', 0) > 0
                checks['direct_record_views'] = result['record_views'].get('calls', 0) > 0
                checks['direct_effect_basis'] = result['effect_basis_transfer'].get('direct', 0) > 0
                checks['direct_world_effects'] = locations.get('products', 0) > 0
                checks['direct_vehicle_calls'] = all(result['vehicle_calls'].get(k, 0) > 0 for k in
                                                     ('animation', 'suspension', 'requests'))
                checks['direct_effect_parts'] = result['effect_parts_transfer'].get('direct', 0) > 0
                checks['direct_effect_body'] = result['effect_body_transfer'].get('direct', 0) > 0
                checks['direct_effect_scalar'] = result['effect_scalar_transfer'].get('direct', 0) > 0
                checks['direct_prt_resident'] = result['geometry_reads'].get('resident', 0) > 0
                checks['direct_contrail_scalar'] = result['contrail_scalar_transfer'].get('direct', 0) > 0
                checks['direct_marker_parents'] = result['marker_parents'].get('direct', 0) > 0
            ancestry = result['player_ancestry']
            if ancestry:
                related = ancestry.get('calls', -1)
                checks['player_ancestry'] = (
                    0 <= ancestry.get('reverse', -1) <= related
                    and related <= ancestry.get('stores', -1) <= 2 * related
                    and all(ancestry.get(k, -1) >= 0 for k in ('policy', 'inputs', 'writes')))
            inputs = result['matrix_inputs']
            if inputs:
                checks['matrix_inputs'] = (
                    inputs.get('grouped', -1) >= 0 and inputs.get('scalar', -1) >= 0
                    and inputs['grouped'] + inputs['scalar'] > 0
                    and (case != CASES['moving'] or inputs['grouped'] > 0))
            curves = result['particle_curves']
            if curves or case == CASES['moving']:
                sampled = curves.get('direct', 0)
                reasons = sum(curves.get(k, 0) for k in ('service', 'layout', 'complex', 'watched'))
                checks['particle_curves'] = (
                    curves.get('calls', 0) == sampled + reasons > 0
                    and 0 <= curves.get('cubic', -1) <= sampled
                    and 0 <= curves.get('flock', 0) <= sampled
                    and 10 * sampled <= curves.get('writes', -1) <= 12 * sampled
                    and (case != CASES['moving'] or sampled > 0 and reasons == 0))
            candidates, bound, checked, uncertain, edge, skipped = (
                poses.get('vehicle_attachment_' + field, -1)
                for field in ('candidates', 'bound', 'checked', 'uncertain', 'edge', 'skipped'))
            checks['vehicle_attachments'] = (
                0 <= skipped == checked - edge <= checked and uncertain >= 0
                and checked + uncertain <= bound <= candidates
                and (case.players == 1 or candidates == 0)
                and (case != CASES['moving'] or not on_demand_poses or skipped > 0))
            roots, unresolved, retained, omitted = (
                poses.get('vehicle_root_' + field, -1)
                for field in ('checked', 'uncertain', 'edge', 'skipped'))
            in_view = poses.get('vehicle_root_in_view', -1)
            moving, culled = (poses.get('vehicle_moving_' + field, -1) for field in ('checked', 'skipped'))
            checks['vehicle_geometry'] = (
                0 <= omitted == roots - retained <= roots and min(unresolved, in_view) >= 0
                and 0 <= culled <= moving <= roots and culled <= omitted and moving - culled <= retained
                and in_view + roots + unresolved + checked + uncertain == poses.get('vehicle_validated', -1)
                and omitted + skipped == poses.get('vehicle_skipped', -1))
            checks['completed_frame'] = (
                poses.get('command_frames') == case.tick - 1
                and 0 <= poses.get('command_interpolated', -1) <= poses.get('command_deferred', -1)
                and 0 <= poses.get('command_resolved', -1) <= poses.get('command_rows', -1)
                and poses.get('command_rows', 0) > 0)
            if on_demand_poses:
                checks['command_on_demand'] = (
                    poses.get('verified_command_poses') == 0
                    and poses.get('command_resolved', 0) < poses.get('command_rows', 0))
                # Display work must be classified once even if two views
                # request the same object or no visibility query runs.
                checks['placement_accounting'] = all(
                    fields.get('display_' + field, -1) == sum(
                        poses.get(group + '_' + field, -1)
                        for group in ('admitted', 'rejected', 'untested', 'unknown'))
                    for field in ('relocations', 'rebuilds', 'matrices'))
                checks['placement_matrices'] = (
                    fields.get('display_matrices', -1) + fields.get('command_matrices', -1)
                    >= result['node_chains'].get('nodes', 0))
                checks['delayed_matrices'] = all(
                    0 <= fields.get(group + '_unused_matrices', -1)
                    <= fields.get(group + '_delayed_matrices', -1)
                    <= fields.get(group + '_matrices', -1)
                    for group in ('display', 'command'))
                # The fallback can be visible even if the source queue
                # rejected the tag. Require a submitted draw in every case.
                checks['view_dependency_counts'] = rejected_pose_evidence(poses, case.players)
                if case in (CASES['effects'], CASES['moving'], CASES['audio-split'],
                            CASES['cluster-visits'], CASES['coagulation']):
                    # On the effects route every validated tag still
                    # intersects the camera, including changing poses.
                    # Confirm the independent draws survive without
                    # even asking for a larger geometry bound.
                    if case == CASES['effects']:
                        checks['vehicle_retention'] = (
                            in_view == poses.get('vehicle_validated') and in_view > 0
                            and poses.get('vehicle_skipped') == 0
                            and poses.get('fallback_interpolated', 0) > 0)
                    else:
                        checks['vehicle_rejection'] = omitted > 0
                        if case in (CASES['audio-split'], CASES['cluster-visits'], CASES['coagulation']):
                            checks['moving_vehicle_rejection'] = culled > 0
                    checks['vehicle_visibility'] = (
                        0 < poses.get('vehicle_validated', 0) <= poses.get('vehicle_candidates', 0)
                        and poses.get('rejected_rows', 0) > 0)
            else:
                checks['verified_rows'] = (poses.get('verified_world_poses') == poses.get('sealed_rows')
                                           and poses.get('verified_command_poses') == poses.get('command_rows'))
            if case == CASES['moving']:
                placement, contacts = result['placement'], result['collection']
                slide = result['slide']
                basis = result['motion_basis']
                checks['motion_basis'] = (basis.get('horizontal', 0) > 0 and basis.get('stores', 0) > 0
                                          and basis.get('refused') == 0)
                motion = result['platform_motion']
                checks['platform_motion'] = (motion.get('ground', 0) > 0 and motion.get('planar', 0) > 0
                                             and motion.get('stores', 0) > 0 and motion.get('refused') == 0)
                support = result['platform_support']
                markers = result['markers']
                trigger = result['trigger']
                search = result['record_search']
                checks['record_search'] = (
                    0 < search.get('matches', 0) <= search.get('probed', -1) <= search.get('direct', -1)
                    and search.get('fields', 0) >= search.get('probed', -1)
                    and search.get('declined') == search.get('indirect') == 0)
                checks['model_light_jobs'] = (
                    0 < jobs.get('model_light_jobs', 0) <= jobs.get('camera_jobs', -1)
                    and jobs['model_light_jobs'] <= jobs.get('model_light_commands', -1)
                    <= jobs.get('model_light_ranges', -1))
                groups = result['field_groups']
                checks['field_groups'] = (
                    groups.get('fields', 0) > groups.get('groups', 0) > 0 and groups.get('declined') == 0
                    and groups.get('copies', 0) > 0 and groups.get('words') == 9 * groups['copies'])
                chains = result['node_chains']
                delayed = sum(fields.get(group + '_delayed_matrices', 0) for group in ('command', 'display'))
                checks['node_chains'] = (
                    0 < chains.get('chains', 0) <= chains.get('nodes', -1) < chains.get('stores', 0)
                    and chains.get('direct_stores', -1) + 20 * delayed == chains.get('stores')
                    and chains.get('declined') == 0)
                checks['default_orientations'] = (
                    0 < chains.get('defaults', 0) <= chains.get('orientations', -1)
                    and chains.get('orientation_stores') == 8 * chains['orientations'])
                checks['codec_setup'] = (
                    chains.get('codec_stores', 0) > 0 and chains['codec_stores'] ==
                    22 * chains.get('tracks', -1) + 16 * chains.get('channels', -1))
                sampling = result['codec_sampling']
                checks['codec_sampling'] = (
                    sampling['live'].get('setups', 0) > 0 and sampling['live'].get('declined') == 0
                    and sampling['placement'].get('setups', 0) > 0
                    and all(row.get('selections', 0) > 0 and row.get('rotations', 0) > 0
                            and row.get('stores') ==
                            42 * row['setups'] + 7 * row['selections'] + 9 * row['rotations']
                            for row in sampling.values()))
                closest = result['collection_closest']
                calls = closest.get('calls', 0)
                checks['collection_closest'] = (
                    calls > 0 and closest.get('direct_returns') == calls
                    and closest.get('grouped_stores') == 10 * calls and closest.get('body_slots') == 2 * calls
                    and all(closest.get(key) == 0 for key in ('late_returns', 'inactive', 'layout', 'guarded')))
                polygon = result['collection_polygon']
                checks['collection_polygon'] = (
                    0 < polygon.get('transformed', 0) <= polygon.get('calls', 0)
                    < polygon.get('corners', 0) < polygon.get('stores', -1)
                    and polygon.get('invalid') == polygon.get('guarded') == 0)
                it = result['iterator']
                checks['iterator'] = (
                    0 < it.get('matched', 0) < it.get('direct', 0) <= it.get('rows', -1)
                    and it.get('fields', 0) > it.get('rows', 0)
                    and it.get('stores', 0) >= 6 * it['direct'] + it['matched'] and it.get('declined') == 0)
                definitions = result['definitions']
                checks['definitions'] = (
                    0 < definitions.get('bound', 0) <= definitions.get('accessors', -1)
                    and definitions.get('elements', 0) > 0
                    and definitions['elements'] == sum(definitions.get(k, -1) for k in ('effects', 'fixed', 'missing'))
                    and definitions.get('stores') == 2 * (definitions['elements'] + definitions['accessors'])
                    + 4 * definitions['bound'])
                descriptors = result['descriptor_nodes']
                typed_sites = result['descriptor_typed_returns']
                checks['descriptor_nodes'] = (
                    0 < descriptors.get('typed', 0) == descriptors.get('batches', -1) <= descriptors.get('words', -1)
                    and 'other' not in typed_sites and sum(typed_sites.values()) == descriptors['typed']
                    and descriptors.get('entered') == descriptors.get('declined') == 0)
                checks['resource_query'] = result['resource_query'].get('direct', 0) > 0
                gather = result['matrix_gather']
                checks['matrix_gather'] = (gather.get('products', 0) > 0
                                           and 0 <= gather.get('world_fields', 0) <= gather.get('world_markers', 0)
                                           <= gather.get('markers', 0))
                checks['frame_slots'] = result['frame_slots'].get('direct', 0) > 0
                checks['direct_player_walk'] = all(result['player_walk'].get(k, 0) > 0 for k in
                                                    ('linked', 'active', 'matched'))
                checks['trigger'] = (trigger.get('calls', 0) > 0 and trigger.get('refused') == 0
                                     and trigger['calls'] == trigger.get('inactive', 0)
                                     + trigger.get('held', 0) + trigger.get('clears', 0))
                reset = result['effect_reset']
                checks['effect_reset'] = (
                    reset.get('events', 0) > 0 and reset.get('components', 0) > 0
                    and reset.get('variable', 0) > 0 and reset.get('samples', 0) > 0
                    and reset.get('intervals', 0) > 0 and reset.get('interval_fallbacks') == 0
                    and reset.get('random') == 0
                    and reset.get('links', 0) > 0 and reset.get('stores', 0) > 0 and reset.get('refused') == 0)
                creation = result['effect_creation']
                checks['effect_creation'] = (
                    all(creation.get(key, 0) > 0 for key in
                        ('create', 'allocate', 'restart', 'placement', 'locations', 'handles', 'direct', 'stores'))
                    and creation.get('refused') == creation.get('resumed') == 0)
                requests = result['effect_requests']
                checks['effect_requests'] = (
                    all(requests.get(key, 0) > 0 for key in
                        ('directions', 'attached', 'sound', 'local', 'zoom', 'direct', 'stores'))
                    and requests.get('refused') == requests.get('resumed') == 0)
                bitmap = result['bitmap']
                checks['bitmap'] = (
                    bitmap.get('calls', 0) > 0 and bitmap.get('stores', 0) > 0
                    and bitmap['calls'] == bitmap.get('resident', 0) + bitmap.get('misses', 0)
                    and bitmap['calls'] == sum(bitmap.get(k, 0) for k in ('software', 'cache', 'direct'))
                    and bitmap.get('refused') == 0)
                checks['markers'] = (
                    markers.get('vehicle', 0) > 0 and markers.get('world', 0) > 0
                    and markers.get('stores', 0) == 4 * (markers['vehicle'] + markers['world'])
                    + 3 * markers.get('inherited', 0) and markers.get('refused') == 0)
                checks['platform_support'] = (
                    support.get('empty', 0) + support.get('scans', 0) == case.tick
                    and 0 < support.get('carried', 0) <= support.get('selected', 0) <= support['scans']
                    and support.get('stores', 0) > 0 and support.get('refused') == 0)
                cache = result['display_cache']
                checks['display_cache'] = (cache.get('cleanups', 0) >= case.tick
                                           and cache.get('pressure', 0) > 0 and cache.get('stores', 0) > 0
                                           and cache.get('refused') == cache.get('queued') == cache.get('busy') == 0)
                machine = result['machine_palettes']
                checks['machine_palettes'] = (
                    0 < machine.get('resolved', 0) < machine.get('deferred', 0)
                    <= machine.get('evaluated', 0))
                checks['slide'] = (slide.get('contacts', 0) > 0 and slide.get('normals', 0) > 0
                                   and slide.get('stores', 0) > 0 and slide.get('refused') == 0)
                lens = result['lens_draw']
                checks['lens_draw'] = (lens.get('sources', 0) > 0 and lens.get('views', 0) > 0
                                       and lens.get('reflections', 0) >= lens.get('quads', 0) > 0
                                       and 0 < lens.get('vertices', 0) <= lens['quads'] * 4
                                       and lens['vertices'] % 4 == 0)
                checks['placement'] = 0 < placement.get('direct', 0) <= placement.get('calls', 0)
                checks['contacts'] = (contacts.get('roots', 0) > 0 and
                                      0 < contacts.get('exchanges', 0) + contacts.get('appends', 0)
                                      <= contacts.get('attempts', 0))
            # The 12D policy disables this fixed-shadow submission for
            # split cameras. Require the same absence on both sides.
            checks['direct_model'] = (not units if case.players > 1 else (
                units.get('direct_calls', 0) >= units.get('section_residues', 0) > 0
                and all(units.get(k) == 0 for k in ('grouped_pushes', 'scalar_pushes',
                                                    'grouped_reads', 'scalar_reads'))))
            phases = result['object_phases']
            children = result['mopp_children']
            if children or case == CASES['moving']:
                checks['mopp_children'] = (
                    0 <= children.get('appended', -1) <= children.get('returns', -1)
                    <= children.get('direct', -1) <= children.get('calls', -1)
                    and (case != CASES['moving'] or children.get('appended', 0) > 0))
            damage = result['frame_damage']
            direct = damage.get('direct', -1)
            routed = damage.get('routed', -1)
            damage_rows = [row for row in result['services'] if row['site'] == 'be557' and row['target'] == 'd8330']
            checks['frame_damage'] = (
                min(direct, routed) >= 0 and all(row['route'] in ('direct', 'routed') for row in damage_rows)
                and direct == sum(row['calls'] for row in damage_rows if row['route'] == 'direct')
                and routed == sum(row['calls'] for row in damage_rows if row['route'] == 'routed')
                and result['damage_object'].get('calls', 0) <= routed
                and damage.get('stack_reads_saved') == 6 * direct and damage.get('stores') == 9 * direct
                and (case != CASES['moving'] or direct > 0))
            checks['service_counts'] = (
                phases.get('omitted') == 0 and
                sum(row['calls'] for row in result['services']) == phases.get('services', 0) > 0)
            checks['object_phases'] = (
                phases.get('updates') == phases.get('moves') == phases.get('late') == case.tick
                and phases.get('objects', 0) >= phases.get('types', 0) > 0
                and phases.get('table_fields', 0) > phases.get('table_views', 0) > 0
                and phases.get('stack_reads') == 0
                and phases.get('refused') == phases.get('fallbacks') == 0)
            checks['render_storage'] = (
                fields.get('render_frames') == poses.get('sealed_frames') == displays
                and fields.get('completed_frames') == case.tick - 1
                and fields.get('private_bytes', 0) > 0
                and 0 < fields.get('retained_writes', 0) <= fields.get('field_writes', 0)
                and fields.get('journal_frames') == fields.get('undo_writes') == fields.get('undo_bytes') == 0)
            checks['native_bounds'] = result['visibility']['main'].get('bound_views', 0) > 0
            checks['anchors'] = poses.get('sealed_anchors') == 0
            checks['scene_sample'] = (
                0 < jobs.get('sample_jobs', 0) <= displays
                and jobs.get('sample_compute_ns', 0) > 0 and jobs.get('sample_wait_ns', -1) >= 0
                and 0 <= jobs.get('sample_overlap_ns', -1) <= jobs.get('sample_compute_ns', -1)
                and jobs.get('sample_retries') == 0)
            checks['camera_jobs'] = (
                jobs.get('camera_jobs', 0) > 0 and jobs.get('ready_ns', 0) > 0
                and jobs.get('bsp_jobs', 0) > 0
                and 0 <= jobs.get('camera_wait_ns', -1) <= jobs.get('camera_batch_ns', 0)
                and jobs.get('display_first', 0) + jobs.get('command_first', 0) == displays)
            checks['shadow_jobs'] = (
                0 <= jobs.get('shadow_jobs', -1) == jobs.get('sealed_roots') <= jobs.get('camera_jobs', -1)
                and jobs.get('shadow_job_draws', -1) >= 0
                and (jobs.get('shadow_jobs', 0) > 0 or jobs.get('shadow_job_draws') == 0)
                and (case != CASES['moving'] or jobs.get('shadow_job_draws', 0) > 0))
            checks['deferred_skin'] = (
                0 <= jobs.get('late_unit_skins', -1) <= jobs.get('late_unit_requests', -1)
                and jobs.get('late_unit_vertices', -1) >= jobs['late_unit_skins']
                and (jobs['late_unit_skins'] > 0 or jobs['late_unit_vertices'] == 0)
                and (case.players == 1 or jobs['late_unit_requests'] == 0)
                and (case != CASES['moving'] or jobs.get('late_unit_skins', 0) > 0))
            checks['completed_pose_reads'] = (
                poses.get('collector_pose_borrows', -1) >= 0 and poses.get('vehicle_pose_borrows', -1) >= 0
                and poses.get('body_pose_borrows', -1) >= 0
                and (case != CASES['moving'] or
                     (poses['collector_pose_borrows'] > 0 and poses['vehicle_pose_borrows'] > 0)))
            checks['scene_preparation'] = (
                jobs.get('inline_scene_frames', -1) + jobs.get('late_scene_frames', -1) == displays
                and all(0 <= jobs.get(f'{phase}_scene_calls', -1) <= 6 * jobs.get(f'{phase}_scene_frames', -1)
                        and jobs.get(f'{phase}_scene_ns', -1) >= 0 for phase in ('inline', 'late'))
                and (case != CASES['moving'] or jobs.get('late_scene_calls', 0) > 0))
            checks['handoffs'] = (
                jobs.get('stepped_frames', 0) + jobs.get('repeated_frames', 0) == displays
                and jobs.get('stepped_ready_ns', 0) + jobs.get('repeated_ready_ns', 0) == jobs.get('ready_ns')
                and jobs.get('stepped_prepare_ns', 0) + jobs.get('repeated_prepare_ns', 0) == jobs.get('prepare_ns')
                and jobs.get('stepped_release_ns', 0) + jobs.get('repeated_release_ns', 0)
                + jobs.get('independent_ns', 0) == jobs.get('prepare_ns'))
        try:
            result['timings'] = host_spans(Path(env['HALO2_RENDER_TIMINGS']), case, displays)
            checks['timings'] = True
        except (OSError, KeyError, TypeError, ValueError) as error:
            checks['timings'] = False
            result['timing_error'] = str(error)
    try:
        result['banks'] = bank_evidence(bank, log)
        counts = result['banks']['counts']
        checks['commands'] = counts['main'] == displays * case.players
        # The original 12D policy disables fixed shadows in split screen.
        # Each viewport must still produce its own main bank.
        checks['shadows'] = counts['shadow'] > 0 if case.players == 1 else counts['shadow'] == 0
    except (OSError, ValueError, KeyError) as error:
        checks['commands'] = False
        result['command_error'] = str(error)
    if not all(checks.values()):
        result['tail'] = log[-1500:]
    return result, states, audio, pixels


def compare(runtime, reference, maps, case, folder, display, *, require_independent=False,
            require_native_frame=False, finish_order=None, on_demand_poses=False, require_native_execution=False,
            late_placement_matrices=False, cull_vehicle_attachments=False, verify_visibility=False,
            reference_cache_clock=False):
    paired_execution = require_native_execution and require_native_frame and runtime == reference
    options = dict(require_independent=require_independent, require_native_frame=require_native_frame,
                   inspect_pair_returns=paired_execution, reference_cache_clock=reference_cache_clock,
                   finish_order=finish_order, on_demand_poses=on_demand_poses,
                   late_placement_matrices=late_placement_matrices,
                   cull_vehicle_attachments=cull_vehicle_attachments, verify_visibility=verify_visibility)
    control, states, audio, image = run_case(
        reference, maps, case, 'serial', folder, display,
        require_native_execution=paired_execution, **options)
    actual, new_states, new_audio, new_image = run_case(
        runtime, maps, case, 'isolated', folder, display, require_native_execution=require_native_execution, **options)
    changed_state = first_change(states, new_states)
    changed_audio = first_change(audio, new_audio)
    matches = {
        'script': control['script_sha256'] == actual['script_sha256'],
        'device': bool(control['gpu']) and control['gpu'] == actual['gpu'],
        'gameplay': changed_state is None,
        'endpoint': bool(control['endpoint']) and control['endpoint'] == actual['endpoint'],
        'commands': 'banks' in control and control['banks'] == actual.get('banks'),
        'image': bool(image) and image == new_image,
        'audio': changed_audio is None,
    }
    if reference_cache_clock:
        matches['cache_clock'] = control['cache_clock'] == actual['cache_clock']
    if paired_execution:
        matches.update(compare_pair_returns(folder, control, actual))
    if require_independent and 'direct_calls' in actual['model_units']:
        def calls(row, kind):
            counts = row['model_units']
            return (counts.get('direct_calls', 0) + counts.get('grouped_' + kind, 0)
                    + counts.get('scalar_' + kind, 0))
        matches['model_units'] = (
            calls(control, 'pushes') == calls(control, 'reads') ==
            calls(actual, 'reads') == calls(actual, 'pushes') > 0)
    if require_native_frame:
        matches['dynamic_cpu_inputs'] = dynamic_cpu_evidence(control, actual)
    if require_native_frame and runtime == reference:
        eager = control['eager_node_storage']
        matches['observed_eager_storage'] = (
            frame_transfer_checks({'eager_node_storage': eager}).get('eager_node_storage', False)
            and not control['consumer_node_storage']
            and all(eager.get(k, 0) > 0 for k in ('matrices', 'bounds', 'rebuilds', 'consumers')))
        matches['reference_cull_work'] = cull_work_evidence(control['cull_work'], reference=True)
        matches['reference_shadow_fp'] = shadow_fp_evidence(control['receiver_transfers'], control['shadow_fp'])
        matches['observed_control'] = (
            (not control['model_units'] if case.players > 1 else control['model_units'].get('direct_calls') == 0)
            and control['object_phases'].get('refused') == 3 * case.tick
            and control['frame_damage'].get('direct', 0) == control['mopp_children'].get('direct', 0) == 0
            and not control['slide'] and not control['lens_draw'] and not control['motion_basis']
            and not control['platform_motion'] and not control['display_cache']
            and not control['platform_support'] and not control['services']
            and not control['markers'] and not control['effect_reset']
            and not control['trigger'] and not control['effect_creation']
            and not control['bitmap'] and not control['effect_requests'] and not control['record_search']
            and not control['field_groups'] and not control['node_chains']
            and not control['particle_curves']
            and control['matrix_inputs'].get('grouped', 0) == 0
            and not control['player_ancestry'].get('calls', 0)
            and not control['marker_groups'].get('calls', 0)
            and not control['marker_emission'].get('calls', 0)
            and not control['indexed_gate'].get('calls', 0)
            and not control['pair_transforms'] and not control['frame_attachments']
            and not control['attachment_lens'].get('pairs', 0)
            and not control['object_scalar'].get('calls', 0)
            and not control['light_scalar'].get('calls', 0)
            and not control['effect_event_fields'].get('reads', 0)
            and not control['resource_scans'] and not control['light_reconnect'].get('calls', 0)
            and not control['node_rebuild'].get('calls', 0)
            and not control['effect_basis_fields'].get('accepted', 0)
            and not control['pair_simplex'] and not control['object_sound'].get('calls', 0)
            and not control['effect_location_fields'].get('accepted', 0)
            and not control['collection_arguments'] and not control['object_marker'].get('calls', 0)
            and not control['motion_position'].get('direct', 0)
            and not control['body_island'].get('transform', 0) and not control['body_island'].get('tick', 0)
            and not control['body_snapshot'] and not control['mopp_ray_arguments'] and not control['mopp_programs']
            and not control['surface_filters']
            and not control['frame_sphere_bounds']
            and not control['bound_sweep'] and not control['bound_reserve'] and not control['bound_compose']
            and not control['bound_release'] and not control['curve_remainder']
            and not control['fixed_queries'] and not control['integer_queries'] and not control['swarm_inputs']
            and not control['effect_datum_calls']
            and not control['effect_vector'].get('calls', 0)
            and not control['attachment_scale'].get('calls', 0)
            and not control['first_person_camera_inputs'].get('calls', 0) and not control['local_shape_types'].get('calls', 0)
            and not control['first_person_attachment_inputs'].get('calls', 0)
            and not control['moving_shape_types'].get('calls', 0)
            and not control['light_model'].get('calls', 0)
            and not control['function_rows'].get('indexed', 0) and not control['function_literals'].get('forwarded', 0)
            and not control['particle_root'].get('calls', 0)
            and not control['wake_tree'].get('calls', 0)
            and command_field_evidence(control['command_fields'], disabled=True)
            and not control['item_detach'].get('calls', 0) and not control['damage_object'].get('calls', 0)
            and not control['motion_vectors'] and not control['frame_acceleration']
            and not control['vehicle_section_deformation']
            and not control['motion_sensor_masks'].get('direct', 0)
            and not control['lens_plan'] and not control['fade_model'].get('direct', 0)
            and not control['fade_shadow'].get('direct', 0)
            and not control['contact_material'] and not control['rejection_stack']
            and not control['body_matrix'] and not control['cast_controls'] and not control['hud_reserve']
            and not control['emitter_basis'] and not control['loop_root'] and not control['audio_root']
            and not control['audio_scalar'] and not control['audio_distance'] and not control['query_ray']
            and not control['wheel_contacts'] and not control['contact_key']
            and not control['type_objects'].get('posted', 0)
            and not control['update_calls'] and not control['frame_inverses'] and not control['instance_query']
            and not control['frame_body_queries']
            and all(control['placement_disks'].get(k, 0) == 0 for k in ('direct', 'vertices', 'exceptional'))
            and not control['presented_locations'].get('checks', 0)
            and all(control['shadow_object_runs'].get(k, 0) == 0 for k in ('windows', 'reused', 'uses'))
            and control['deferred_chains'].get('disabled', 0) == control['deferred_chains'].get('attempts', 0)
            and all(control['deferred_chains'].get(k, 0) == 0 for k in
                    ('direct', 'nodes', 'stores', 'ranges', 'math', 'refused', 'claimed', 'claimed_nodes'))
            and all(control['vehicle_section_skins'].get(k, 0) == 0
                    for k in ('compact', 'poses', 'corners', 'inputs', 'draws', 'selected'))
            and not control['render_object_rows']
            and all(control['model_cache_links'].get(k, 0) == 0 for k in ('contexts', 'checks', 'tables', 'stamps'))
            and all(control[key].get(k, 0) == 0 for key in ('model_main_stores', 'model_light_stores')
                    for k in ('direct', 'bytes'))
            and all(control['inline_bitmap_stamps'].get(k, 0) == 0
                    for k in ('direct', 'changed', 'bytes', 'declined', 'mismatch'))
            and not control['body_rotation'] and not control['phantom_velocity'] and not control['component_frame']
            and not control['phantom_channels']
            and not control['particle_direction'] and not control['component_island']
            and not control['surface_polygons'].get('stores', 0) and not control['submission_defaults'].get('grouped', 0)
            and not control['section_writes'].get('window_stores', 0)
            and not control['marked_submission'].get('direct', 0)
            and not control['weld_predicate'] and not control['node_storage'] and not control['rebuild_storage']
            and not control['move_nodes'].get('matrices', 0) and not control['move_nodes'].get('bounds', 0)
            and not control['effect_update'].get('direct', 0) and not control['object_leaves'].get('calls', 0)
            and not control['effect_systems'].get('direct', 0) and not control['camera_product'].get('calls', 0)
            and not control['attachment_marker'].get('calls', 0) and not control['particle_rays'].get('arguments', 0)
            and not control['node_callers'].get('stores', 0) and not control['object_audio'].get('inputs', 0)
            and not control['effect_transfer'].get('direct', 0)
            and not control['lightmap_rays'].get('arguments', 0) and not control['audio_emitters'].get('inputs', 0)
            and not control['event_transfer'].get('direct', 0)
            and not control['iterator_transfer'].get('direct', 0) and not control['agent_pairs'].get('stores', 0)
            and not control['steering_power'].get('stores', 0) and not control['marker_rotation'].get('calls', 0)
            and not control['damage_marker'].get('calls', 0) and not control['gameplay_rays'].get('arguments', 0)
            and not control['camera_aim'].get('inputs', 0) and not control['sphere_flood'].get('inputs', 0)
            and not control['camera_basis'] and not control['aim_targets']
            and not control['player_sphere'].get('inputs', 0) and not control['facing_basis'].get('direct', 0)
            and not control['collection_update'].get('arguments', 0)
            and not control['view_model_roots']
            and not control['first_person_models'] and not control['marker_parents'].get('direct', 0)
            and not control['channel_seeks'] and not control['record_views']
            and not control['effect_basis_transfer'].get('direct', 0) and not control['world_effect_locations']
            and not control['vehicle_calls'] and not control['effect_parts_transfer'].get('direct', 0)
            and not control['effect_body_transfer'].get('direct', 0)
            and not control['effect_scalar_transfer'].get('direct', 0)
            and not control['contrail_scalar_transfer'].get('calls', 0)
            and not control['simplex'] and not control['collection_simplex']
            and not control['audio_markers'].get('calls', 0) and not control['portal_gain'].get('direct', 0)
            and not control['attachment_product'].get('calls', 0)
            and not control['attachment_resets'] and not control['record_steps']
            and not control['hull_support']
            and not control['orientation'] and not control['kind_slots']
            and not control['machine_property'] and not control['convex_bounds']
            and not control['geometry_inputs'].get('posted', 0)
            and not control['geometry_reads'].get('requests', 0)
            and not control['geometry_reads'].get('calls', 0) and not control['first_person_callers'].get('calls', 0)
            and not any(control['codec_sampling'].values())
            and control['bsp_light_materials'].get('diffuse_variants', 0) == 0
            and not any(control['receiver_transfers'].get('134c39', {}).values())
            and not any(control['receiver_transfers'].get(site, {}).get('joined', 0)
                        for site in ('134e2a', '134ee0'))
            and control['collection_closest'].get('calls', 0) == control['collection_polygon'].get('calls', 0) == 0
            # The serial executor also publishes completed rows. Its reference
            # attachment path must retain every candidate without culling.
            and control['publication'].get('endpoints') == case.tick - 1
            and control['publication'].get('vehicle_candidates') == control['publication'].get('vehicle_skipped') == 0
            and all(control['publication'].get('vehicle_attachment_' + key) == 0
                    for key in ('candidates', 'bound', 'checked', 'uncertain', 'edge', 'skipped'))
            and not control['iterator'] and not control['descriptor_nodes'] and not control['matrix_gather']
            and not control['channel_positions']
            and not control['definitions'] and not control['resource_query'] and not control['frame_slots']
            and not control['player_walk']
            and control['render_fields'].get('undo_writes', 0) > 0
            and control['completed_body_fields'].get('samples', 0)
            == control['completed_body_fields'].get('journal', -1) > 0
            and control['completed_body_fields'].get('writes') == 0
            and control['placement'].get('direct', 0) == 0
            and control['collection'].get('exchanges', 0) == control['collection'].get('appends', 0) == 0
            and control['visibility']['main'].get('bound_views') == 0
            and all(bool(control['visibility'][k]) == bool(v) for k, v in actual['visibility'].items()))
    if require_independent:
        # The pre-change port has neither visibility counters nor private
        # body-field accounting. Its output comparison cannot establish order.
        paired = (runtime == reference or 'journal' in control['completed_body_fields']
                  or any(control['visibility'].values()))
        matches.update(visibility_evidence(control['visibility'], actual['visibility'], paired=paired))
        if verify_visibility:
            matches.update(ordered_visibility_evidence(control, actual, case))
        if case.verify or case.verify_deferred:
            matches.update(cluster_visit_evidence(
                control['cluster_visits'], actual['cluster_visits'], displays=case.displays, paired=paired,
                require_ahead=case == CASES['cluster-visits']))
        if case.verify_deferred:
            deferred_pair = runtime == reference or control['deferred_reported']
            matches.update(deferred_node_evidence(
                control['deferred_nodes'], actual['deferred_nodes'], displays=case.displays,
                completed=actual['world'].get('deferred_nodes'), paired=deferred_pair))
    result = dict(case=asdict(case), matches=matches, runs=[control, actual],
                  passed=all(matches.values()) and all(control['checks'].values()) and all(actual['checks'].values()))
    if require_independent and case.verify_deferred:
        result['deferred_comparison'] = ('paired' if deferred_pair else
                                         'candidate only, external reference lacks the deferred digest')
    if changed_state is not None:
        result['first_different_step'] = changed_state + 1
    if changed_audio is not None:
        result['first_different_mix'] = changed_audio + 1
    if image and new_image and image != new_image:
        result['image_difference'] = parity.describe(image, new_image)
    return result


def compare_prior_samples(results, item, folder):
    # The full bank stream includes inactive rows. Replaying the last command
    # through a later display must extend that exact stream without advancing
    # gameplay. Check this across runs as well as between the two owners.
    if not item['passed'] or item['case']['capture_sample'] == 1:
        return
    new = item['runs'][1]
    target = item['case']
    with (folder / 'isolated.banks').open('rb') as stream, mmap.mmap(
            stream.fileno(), 0, access=mmap.ACCESS_READ) as bank:
        for name, earlier in results.items():
            sample = earlier['case']['capture_sample']
            if (not earlier['passed'] or sample >= target['capture_sample'] or
                    earlier['case'] != dict(target, capture_sample=sample)):
                continue
            previous = earlier['runs'][1]
            length = previous['banks']['bytes']
            with memoryview(bank)[:length] as data:
                prefix = hashlib.sha256(data).hexdigest()
            checks = {
                'gameplay': previous['state_sha256'] == new['state_sha256'],
                'script': previous['script_sha256'] == new['script_sha256'],
                'device': previous['gpu'] == new['gpu'],
                'commands': length < len(bank) and prefix == previous['banks']['sha256'],
                'changed_image': previous['image_sha256'] != new['image_sha256'],
            }
            item.setdefault('prior_samples', {})[name] = dict(bytes=length, sha256=prefix, checks=checks)
            item['passed'] &= all(checks.values())


def compare_cadence(results):
    # The samples deliberately show different poses, so pictures and bank
    # streams compare only against the same schedule. The gameplay command
    # stream must agree across schedules as well.
    pairs = []
    for first, second in (('single', 'effects'), ('split-single', 'split')):
        if first not in results or second not in results:
            continue
        a, b = results[first]['runs'][1], results[second]['runs'][1]
        checks = {key: bool(a[key]) and a[key] == b[key]
                  for key in ('script_sha256', 'gpu', 'states', 'state_sha256')}
        pairs.append(dict(cases=[first, second], checks=checks, passed=all(checks.values())))
    return pairs


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--runtime', type=Path, required=True)
    parser.add_argument('--reference-runtime', type=Path,
                        help='Serial executable, defaults to the same binary as --runtime')
    parser.add_argument('--maps', type=Path, default=parity.MAPS)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--require-independent', action='store_true',
                        help='Verify display execution, overlap on moving and exact reuse on moving and effects')
    parser.add_argument('--require-native-frame', action='store_true',
                        help='Also require native submissions, field ownership, bounds and camera jobs')
    parser.add_argument('--require-native-execution', action='store_true',
                        help='Require zero translated statements across the seven candidate phases. With the same '
                             'accounting executable and --require-native-frame, also measure reference stack accesses.')
    parser.add_argument('--on-demand-poses', action='store_true',
                        help='Check rejection and submitted bytes without forcing every palette during verification')
    parser.add_argument('--verify-visibility', action='store_true',
                        help='Compare ordered cluster, camera and pose evidence from two instrumented runtimes')
    parser.add_argument('--late-placement-matrices', action='store_true',
                        help='Include eligible chains below the default 12-node threshold in the isolated run')
    parser.add_argument('--cull-vehicle-attachments', action='store_true',
                        help='Explicitly enable the default vehicle attachment checks in the isolated run')
    parser.add_argument('--reference-cache-clock', action='store_true',
                        help='Advance only the 12F110 cache clock at 30 Hz in both runtimes for repeated CPU checks')
    parser.add_argument('--finish-order', choices=('command', 'display'),
                        help='Force either side to complete first on the independent executor')
    parser.add_argument('--case', choices=CASES, action='append', help='Select a built-in case, repeatable')
    parser.add_argument('--map', action='append', dest='additional_maps',
                        help='Test another multiplayer map by stem. With no --case or --map, run the built-ins.')
    parser.add_argument('--display', default=os.environ.get('DISPLAY'), help='X11 display for the hidden Vulkan window')
    args = parser.parse_args()
    if args.verify_visibility:
        args.on_demand_poses = True
    if (args.require_native_frame or args.finish_order or args.on_demand_poses
            or args.require_native_execution or args.late_placement_matrices or args.cull_vehicle_attachments):
        args.require_independent = True
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run through tools/run_test.py to own capture storage')
    # Inherited reference switches can silently put both captures on the serial path.
    for key in list(os.environ):
        if key.startswith('HALO2_') and key != 'HALO2_TEST_SCRATCH':
            os.environ.pop(key)
    runtime = args.runtime.resolve(strict=True)
    reference = (args.reference_runtime or runtime).resolve(strict=True)
    maps = args.maps.resolve(strict=True)
    cases = {key: CASES[key] for key in args.case or ()}
    for name in args.additional_maps or ():
        if not re.fullmatch('[a-z0-9_]+', name):
            parser.error('Expected a multiplayer map stem without a directory or extension')
        # Neither spawn sees a fixed shadow during the 67-tick route.
        # Keep the nonempty shadow requirement and reach the next sightline.
        ticks = 380 if name in ('backwash', 'turf') else 67
        cases['map-' + name] = Case(1, ticks, 2, map_name=name, fire=(40, 56))
    cases = cases or CASES
    files = [runtime, reference, Path(__file__), Path(parity.__file__),
             Path(__file__).with_name('qualify_native_tu15_large_sphere_renderer.py'),
             Path(__file__).with_name('validate_weapon_runtime_tu15.py')]
    files += sorted({maps / (case.map_name + '.map') for case in cases.values()})
    if args.require_native_execution:
        files += [Path(__file__).with_name(name) for name in
                  ('native_execution_report.py', 'native_metadata.py', 'native_service_observations.py')]
    if args.report.exists() and any(args.report.samefile(p) for p in files if p.exists()):
        parser.error('Report would overwrite a test input')
    hashes = {str(p): parity.file_sha256(p) for p in files}
    if not all(hashes.values()):
        parser.error('Runtime, helper or required map is missing')
    args.report.parent.mkdir(parents=True, exist_ok=True)
    report = dict(input_sha256=hashes, same_binary=hashes[str(runtime)] == hashes[str(reference)],
                  reference_cache_clock=args.reference_cache_clock,
                  verify_visibility=args.verify_visibility,
                  require_native_frame=args.require_native_frame, finish_order=args.finish_order,
                  require_native_execution=args.require_native_execution,
                  on_demand_poses=args.on_demand_poses, late_placement_matrices=args.late_placement_matrices,
                  cull_vehicle_attachments=args.cull_vehicle_attachments,
                  require_independent=args.require_independent, requested=list(cases), cases={}, passed=False)
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as temp:
        root = Path(temp)
        def save():
            text = json.dumps(report, indent=2).replace(temp, '@HALO2_TEST_SCRATCH@')
            args.report.write_text(text + '\n')
        save()
        with (nullcontext(args.display) if args.display else private_display(root)) as display:
            for name, case in sorted(cases.items(), key=lambda row: row[1].capture_sample):
                with tempfile.TemporaryDirectory(dir=root) as path:
                    item = compare(runtime, reference, maps, case, Path(path), display,
                                   reference_cache_clock=args.reference_cache_clock,
                                   verify_visibility=args.verify_visibility,
                                   require_independent=args.require_independent,
                                   require_native_frame=args.require_native_frame, finish_order=args.finish_order,
                                   on_demand_poses=args.on_demand_poses,
                                   late_placement_matrices=args.late_placement_matrices,
                                   cull_vehicle_attachments=args.cull_vehicle_attachments,
                                   require_native_execution=args.require_native_execution)
                    compare_prior_samples(report['cases'], item, Path(path))
                report['cases'][name] = item
                print(name, 'PASS' if item['passed'] else 'FAIL', item['matches'], flush=True)
                save()
        report['inputs_unchanged'] = all(parity.file_sha256(path) == expected
                                         for path, expected in hashes.items())
        report['cadence'] = compare_cadence(report['cases'])
        if args.verify_visibility:
            report['visibility_coverage'] = visibility_coverage(report['cases'])
        report['passed'] = (report['inputs_unchanged']
                            and (not args.verify_visibility or report['visibility_coverage']['passed'])
                            and all(c['passed'] for c in report['cases'].values())
                            and all(c['passed'] for c in report['cadence']))
        save()
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
