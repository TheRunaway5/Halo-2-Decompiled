#!/usr/bin/env python3
"""Validate bounded runtime counts or summarize disposable instrumentation coverage."""
import argparse
from collections import Counter,defaultdict
import hashlib
import json
from pathlib import Path
from native_service_observations import native_service_observation
from native_metadata import digest as metadata_digest,load as load_metadata


def digest(path):return metadata_digest(path)


def frame_summary(data, *, limit=16):
    """Reconcile executor phase counters with the independent process totals."""
    keys = {'frame_fields', 'frame_phases', 'frame_rows'}
    if not keys.intersection(data):
        return {}
    counters = ['entries', 'body_entries', 'literal_statements']
    if not keys.issubset(data) or data['frame_fields'] != ['row', 'phase', *counters]:
        raise ValueError('Incomplete frame accounting layout')
    phases = data['frame_phases']
    if (not isinstance(phases, list) or not phases or not all(isinstance(p, str) and p for p in phases)
            or len(phases) != len(set(phases))):
        raise ValueError('Invalid frame phase names')
    rows = data['rows']
    totals = {name: Counter(dict.fromkeys(counters, 0)) for name in phases}
    services = {name: Counter() for name in phases}
    residuals = {name: [] for name in phases}
    seen = set()
    covered = defaultdict(Counter)
    for event in data['frame_rows']:
        if len(event) != 5 or any(type(n) is not int or n < 0 for n in event):
            raise ValueError('Invalid frame counter')
        index, phase, entries, bodies, statements = event
        if (index >= len(rows) or phase >= len(phases) or (index, phase) in seen or
                bodies > statements or not (entries or statements)):
            raise ValueError('Invalid or duplicate frame owner')
        seen.add((index, phase))
        name = phases[phase]
        row = dict(zip(data['row_fields'], rows[index]))
        counts = dict(zip(counters, event[2:]))
        # An activation may start outside a phase. Its first statement and
        # later statements are attributed at the time each actually runs.
        covered[index].update(counts)
        if any(covered[index][k] > row[k] for k in counters):
            raise ValueError('Frame counters exceed the owning process row')
        totals[name].update(counts)
        if not statements:
            continue
        source, pin = data['units'][row['unit']][:2]
        if native_service_observation(source, pin, row['symbol']):
            services[name].update(counts)
        else:
            residuals[name].append(dict(source=source, symbol=row['symbol'],
                                        image=data['image_names'][row['image']], **counts))
    return {'frame_phases': {name: dict(totals=dict(totals[name]),
            native_service_observations=dict(services[name]), literal_rows=len(residuals[name]),
            top_literal_fallbacks=sorted(residuals[name], key=lambda r: -r['literal_statements'])[:limit])
            for name in phases}}


def validate_edges(snapshot):
    """Every activation has exactly one nearest measured parent or a thread root."""
    if 'edge_fields' not in snapshot and 'edge_rows' not in snapshot:
        return
    fields = ['parent_plus_one', 'child_plus_one', 'entries']
    if snapshot.get('edge_fields') != fields or not isinstance(snapshot.get('edge_rows'), list):
        raise ValueError('Incomplete execution edge layout')
    index = snapshot['row_fields'].index('entries')
    totals = [row[index] for row in snapshot['rows']]
    incoming = [0]*len(totals)
    seen = set()
    for record in snapshot['edge_rows']:
        if not isinstance(record, list) or len(record) != 3 or any(type(x) is not int for x in record):
            raise ValueError('Invalid execution edge')
        parent, child, count = record
        if (not 0 <= parent <= len(totals) or not 1 <= child <= len(totals) or count <= 0
                or (parent and not totals[parent-1]) or (parent, child) in seen):
            raise ValueError('Invalid or duplicate execution edge')
        incoming[child-1] += count
        seen.add((parent, child))
    if totals != incoming:
        raise ValueError('Caller totals disagree with measured entries')


def required_counts(snapshot):
    """Reconcile actual required calls and tail transfers with dispatcher entries."""
    if 'required_fields' not in snapshot and 'required_rows' not in snapshot:
        return None
    if (snapshot.get('required_fields') != ['site', 'target', 'tail', 'entries']
            or 'edge_rows' not in snapshot or not isinstance(snapshot.get('required_rows'), list)):
        raise ValueError('Incomplete required-call layout')
    counts = Counter()
    for row in snapshot['required_rows']:
        if not isinstance(row, list) or len(row) != 4 or any(type(v) is not int for v in row):
            raise ValueError('Invalid required-call row')
        site, target, tail, n = row
        key = (site, target, tail)
        if (not 0 <= site <= 0xffffffff or not 0 <= target <= 0xffffffff
                or tail not in (0, 1) or n <= 0 or key in counts):
            raise ValueError('Invalid or duplicate required-call row')
        counts[key] = n
    symbol, entries = (snapshot['row_fields'].index(k) for k in ('symbol', 'entries'))
    total = sum(row[entries] for row in snapshot['rows'] if row[symbol] == 'required_entry_original')
    if sum(counts.values()) != total:
        raise ValueError('Required calls disagree with measured dispatcher entries')
    return counts


DISPATCH_LINK_FIELDS = ['site', 'target', 'tail', 'outgoing', 'owner_plus_one', 'entries']


def dispatch_link_counts(snapshot, calls):
    """An arrival has exactly one caller. A dispatcher can run zero or more instrumented children."""
    if 'dispatch_link_rows' not in snapshot and 'dispatch_link_fields' not in snapshot:
        return None
    if (snapshot.get('dispatch_link_fields') != DISPATCH_LINK_FIELDS or calls is None
            or not isinstance(snapshot.get('dispatch_link_rows'), list)):
        raise ValueError('Incomplete dispatcher link layout')
    symbol = snapshot['row_fields'].index('symbol')
    names = [None, *(row[symbol] for row in snapshot['rows'])]
    expected = Counter()
    for parent, child, n in snapshot['edge_rows']:
        if names[child] == 'required_entry_original':
            expected[0, parent] += n
        if names[parent] == 'required_entry_original':
            expected[1, child] += n
    return validate_dispatch_links(snapshot['dispatch_link_rows'], calls, len(names)-1, expected)


def validate_dispatch_links(rows, calls, owner_count, edges=None):
    by_path, incoming, observed = Counter(), Counter(), Counter()
    for record in rows:
        if not isinstance(record, list) or len(record) != 6 or any(type(x) is not int for x in record):
            raise ValueError('Invalid dispatcher link')
        site, target, tail, outgoing, owner, n = record
        route = site, target, tail
        key = (*route, outgoing, owner)
        if (route not in calls or outgoing not in (0, 1) or not outgoing <= owner <= owner_count
                or n <= 0 or key in by_path):
            raise ValueError('Unknown or duplicate dispatcher link')
        by_path[key] = n
        observed[outgoing, owner] += n
        if not outgoing:
            incoming[route] += n
    if incoming != calls or (edges is not None and observed != edges):
        raise ValueError('Dispatcher links disagree with route or owner counts')
    return by_path


def summarize_dispatch_links(paths):
    owners = sorted({key[-1] for key in paths if key[-1] is not None})
    units = sorted({owner[0] for owner in owners})
    unit_id = {unit: i for i, unit in enumerate(units)}
    ids = {None: 0, **{owner: i for i, owner in enumerate(owners, 1)}}
    rows = sorted([*site, ids[owner], n] for (*site, owner), n in paths.items())
    return dict(scope='Nearest instrumented callers (outgoing=0) and immediate instrumented children '
                      '(outgoing=1) by dispatcher site. Zero is a thread root. Uninstrumented code can '
                      'intervene. Child events are not necessarily calls of the target itself.',
                units=units, owners=[[unit_id[u], *identity] for u, *identity in owners],
                owner_fields=['unit', 'symbol', 'image', 'literal_sites', 'dynamic_forwarders'],
                fields=DISPATCH_LINK_FIELDS, rows=rows,
                arrivals=sum(row[-1] for row in rows if not row[3]),
                children=sum(row[-1] for row in rows if row[3]))


REGISTER_FIELDS = (['site', 'target', 'tail', 'measured', 'unwound', 'same_except_esp', 'gp_except_esp', 'xmm',
                    'eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi', 'eflags', 'fs_base']
                   + [f'xmm{i}_{half}' for half in ('lo', 'hi') for i in range(8)]
                   + ['x87_depth', 'x87_status', 'controls', 'mmx_present'])


def decoded_dispatch_links(frame, calls):
    """Recover source identities, independent of the local report ordinals."""
    table = frame['dispatch_links']
    if (table.get('fields') != DISPATCH_LINK_FIELDS
            or table.get('owner_fields') != ['unit', 'symbol', 'image', 'literal_sites', 'dynamic_forwarders']
            or any(not isinstance(table.get(k), list) for k in ('units', 'owners', 'rows'))):
        raise ValueError('Incomplete dispatcher identity table')
    units = table['units']
    for unit in units:
        if (not isinstance(unit, (tuple, list)) or len(unit) != 4
                or any(not isinstance(field, str) or not field for field in unit)):
            raise ValueError('Invalid dispatcher identity source')
    ids = [None]
    for owner in table['owners']:
        if (not isinstance(owner, list) or len(owner) != 5 or type(owner[0]) is not int
                or not 0 <= owner[0] < len(units) or any(type(k) is not int or k < 0 for k in owner[3:])
                or any(not isinstance(k, str) or not k for k in owner[1:3])):
            raise ValueError('Invalid dispatcher identity')
        ids.append((tuple(units[owner[0]]), *owner[1:]))
    paths = validate_dispatch_links(table['rows'], calls, len(ids)-1)
    decoded = Counter({(*key, ids[owner]): n for (*key, owner), n in paths.items()})
    if len(set(ids)) != len(ids):
        raise ValueError('Duplicate dispatcher identity')
    normalized = summarize_dispatch_links(decoded)
    if (any(table.get(k) != normalized[k] for k in ('owners', 'rows', 'arrivals', 'children'))
            or list(map(tuple, units)) != normalized['units']
            or any(type(table[k]) is not int for k in ('arrivals', 'children'))):
        raise ValueError('Dispatcher identity coverage or totals changed')
    # The frame summary includes the original edges on instrumented runs.
    # Negative controls can retain just the compact identity table.
    if 'callers' in frame:
        graph = frame['callers']
        vertices = [None, *((tuple(graph['units'][unit]), *meta) for unit, *meta in graph['owners'])]
        recorded, expected = Counter(), Counter()
        for (*_, side, owner), n in decoded.items():
            recorded[side, owner] += n
        for a, b, n in graph['rows']:
            parent, child = vertices[a], vertices[b]
            if child[1] == 'required_entry_original':
                expected[0, parent] += n
            if parent and parent[1] == 'required_entry_original':
                expected[1, child] += n
        if recorded != expected:
            raise ValueError('Dispatcher identities changed relative to measured callers')
    return decoded


def register_counts(snapshot, calls):
    if 'register_fields' not in snapshot and 'register_rows' not in snapshot:
        return None
    if (snapshot.get('register_fields') != REGISTER_FIELDS or calls is None
            or not isinstance(snapshot.get('register_rows'), list)):
        raise ValueError('Incomplete register layout')
    counts = Counter()
    for row in snapshot['register_rows']:
        if (not isinstance(row, list) or len(row) != len(REGISTER_FIELDS)
                or any(type(n) is not int or n < 0 for n in row)):
            raise ValueError('Invalid register change row')
        key = tuple(row[:3])
        mark = dict(zip(REGISTER_FIELDS, row, strict=True))
        n = mark['measured']
        if not 0 < n <= calls.get(key, 0) or counts[key, 'measured'] or max(row[4:]) > n:
            raise ValueError('Duplicate or unmatched register changes')

        def union(total, parts):
            if not max(parts) <= total <= sum(parts):
                raise ValueError('Inconsistent counts of changed registers')

        union(mark['gp_except_esp'], [mark[k] for k in ('eax', 'ecx', 'edx', 'ebx', 'ebp', 'esi', 'edi')])
        union(mark['xmm'], [mark[k] for k in REGISTER_FIELDS if k.startswith('xmm') and k != 'xmm'])
        union(n - mark['same_except_esp'], [mark[k] for k in ('gp_except_esp', 'xmm', 'eflags', 'fs_base',
                                                              'x87_depth', 'x87_status', 'controls', 'mmx_present')])
        for field in REGISTER_FIELDS[3:]:
            counts[key, field] = mark[field]
    return counts


GP_ORDER = ('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi')
BYTE_FIELDS = ['site', 'target', 'tail', 'mask', 'unwound', 'entries']


def register_bytes(record, changes, prefix='register_'):
    """Reconcile joint byte deltas with independently counted whole-register changes."""
    fields, rows = prefix+'byte_fields', prefix+'byte_rows'
    if fields not in record and rows not in record:
        return None
    if changes is None or record.get(fields) != BYTE_FIELDS or not isinstance(record.get(rows), list):
        raise ValueError('Incomplete register byte layout')
    result, totals = Counter(), Counter()
    tracked = (*GP_ORDER, 'measured', 'unwound', 'gp_except_esp')
    for row in record[rows]:
        if (not isinstance(row, list) or len(row) != len(BYTE_FIELDS)
                or any(type(n) is not int or n < 0 for n in row)):
            raise ValueError('Invalid register byte row')
        key = tuple(row[:3])
        mask, unwind, count = row[3:]
        event = tuple(row[:5])
        if (mask >= 2**32 or unwind > 1 or not count or result[event]
                or count > changes[key, 'measured']):
            raise ValueError('Duplicate or unmatched register byte mask')
        result[event] = count
        totals[key, 'measured'] += count
        if unwind:
            totals[key, 'unwound'] += count
        if mask & 0xfff0ffff:
            totals[key, 'gp_except_esp'] += count
        for i, reg in enumerate(GP_ORDER):
            if mask & (15 << (4*i)):
                totals[key, reg] += count
    if totals != Counter({key: n for key, n in changes.items() if key[1] in tracked}):
        raise ValueError('Register byte masks differ from whole-register counts')
    return result


def byte_report(histogram, changes):
    if histogram is None:
        return {}
    report = dict(byte_fields=BYTE_FIELDS, byte_rows=[[*event, count] for event, count in sorted(histogram.items())],
                  byte_scope='Bits 4*i through 4*i+3 correspond to the low through high bytes of '
                             'EAX ECX EDX EBX ESP EBP ESI EDI. A set bit means the byte changed.')
    if register_bytes(report, changes, '') != histogram:
        raise ValueError('Changed register byte histogram')
    return report


LANE_FIELDS = ['site', 'target', 'tail', 'gp_bytes', 'xmm_lanes', 'eflags', 'x87_status',
               'x87_control', 'mxcsr', 'other', 'entries']


def register_lanes(record, changes, masks, prefix='register_'):
    """Validate sparse deltas against the GP histogram and independent register totals."""
    fields, rows = prefix+'lane_fields', prefix+'lane_rows'
    if fields not in record and rows not in record:
        return None
    if (changes is None or masks is None or record.get(fields) != LANE_FIELDS
            or not isinstance(record.get(rows), list)):
        raise ValueError('Incomplete register lane layout')
    remaining = masks.copy()
    result, totals = Counter(), Counter()
    for row in record[rows]:
        if (not isinstance(row, list) or len(row) != len(LANE_FIELDS)
                or any(type(n) is not int or n < 0 for n in row)):
            raise ValueError('Invalid register lane row')
        key = tuple(row[:3])
        gp, xmm, flags, status, control, mxcsr, other, count = row[3:]
        event = tuple(row[:-1])
        parent = (*key, gp, other & 1)
        if (not count or count > remaining[parent] or result[event] or other >= 32
                or max(xmm, flags, mxcsr) >= 2**32 or max(status, control) >= 2**16
                or not (xmm or flags or status or control or mxcsr or other & ~1)):
            raise ValueError('Invalid or unmatched register lane mask')
        remaining[parent] -= count
        result[event] = count
        for i in range(8):
            if xmm & (1 << (4*i)):
                totals[key, f'xmm{i}_lo'] += count
            if xmm & (14 << (4*i)):
                totals[key, f'xmm{i}_hi'] += count
        for name, value in (('xmm', xmm), ('eflags', flags), ('fs_base', other & 2),
                            ('x87_depth', other & 4), ('x87_status', status),
                            ('controls', (other & 8) or control or mxcsr), ('mmx_present', other & 16)):
            if value:
                totals[key, name] += count
    for event, n in remaining.items():
        if not event[3] & 0xfff0ffff:
            totals[event[:3], 'same_except_esp'] += n
    tracked = {'same_except_esp', 'xmm', *REGISTER_FIELDS[16:]}
    if totals != Counter({key: n for key, n in changes.items() if key[1] in tracked}):
        raise ValueError('Register lanes differ from whole-register counts')
    return result


def lane_report(lanes, changes, masks):
    if lanes is None:
        return {}
    report = dict(lane_fields=LANE_FIELDS, lane_rows=[[*event, n] for event, n in sorted(lanes.items())],
                  lane_scope='Sparse subset of byte_rows with changes beyond GP. Each nibble of xmm_lanes '
                             'records changed dwords, low lane first. EFLAGS, x87 status and control and '
                             'MXCSR use XOR masks. Bits 0 to 4 of other denote unwind, FS base changed, '
                             'x87 depth changed, control presence changed and MMX presence changed.')
    if register_lanes(report, changes, masks, '') != lanes:
        raise ValueError('Changed register lane histogram')
    return report


def register_report(changes, calls, histogram=None, lanes=None):
    if changes is None:
        return {}
    rows = [[*key, *(changes[key, name] for name in REGISTER_FIELDS[3:])]
            for key in sorted({key for key, _ in changes})]
    checked = register_counts(dict(register_fields=REGISTER_FIELDS, register_rows=rows), calls)
    if checked != changes or any(checked[k, 'measured'] != n for k, n in calls.items()):
        raise ValueError('Register changes do not cover every measured transfer')
    totals = {field: sum(checked[k, field] for k in calls) for field in REGISTER_FIELDS[3:]}
    return dict(register_changes=dict(
        fields=REGISTER_FIELDS, rows=rows, totals=totals,
        **byte_report(histogram, checked), **lane_report(lanes, checked, histogram),
        scope='World dispatcher entry versus return or unwind. The high XMM count combines lanes 1 to 3. '
              'Controls include presence, x87 control and MXCSR. No x87 or MMX payloads sampled. '
              'Counts cover nested effects and changed outputs, not input usage or caller consumption.'))


def observe_registers(frame, calls, summary):
    present = 'register_changes' in frame
    if summary.setdefault('registers_available', present) != present:
        raise ValueError('Mixed register coverage')
    if not present:
        return
    records = frame['register_changes']
    if not isinstance(records, dict):
        raise ValueError('Invalid register report')
    changes = register_counts(dict(register_fields=records.get('fields'), register_rows=records.get('rows')), calls)
    if register_report(changes, calls)['register_changes']['totals'] != records.get('totals'):
        raise ValueError('Register totals differ from rows')
    summary.setdefault('registers', Counter()).update(changes)
    histogram = register_bytes(records, changes, '')
    if summary.setdefault('register_bytes_available', histogram is not None) != (histogram is not None):
        raise ValueError('Mixed register byte coverage')
    if histogram is not None:
        summary.setdefault('register_bytes', Counter()).update(histogram)
    lanes = register_lanes(records, changes, histogram, '')
    if summary.setdefault('register_lanes_available', lanes is not None) != (lanes is not None):
        raise ValueError('Mixed register lane coverage')
    if lanes is not None:
        summary.setdefault('register_lanes', Counter()).update(lanes)


STACK_FIELDS = ['site', 'target', 'tail', 'measured', 'reading', 'viewing',
                'return_reads', 'near_reads', 'return_views', 'near_views']
SCALAR_FIELDS = STACK_FIELDS + ['scalar_reading', 'return_scalars', 'near_scalars']


def validate_stack_row(row, routes, fields=STACK_FIELDS):
    if not isinstance(row, list) or len(row) != len(fields) or any(type(v) is not int or v < 0 for v in row):
        raise ValueError('Invalid stack access row')
    site, target, tail, measured, reading, viewing, _, reads, _, views = row[:len(STACK_FIELDS)]
    key = (site, target, tail)
    if (not 0 < measured <= routes[key] or max(reading, viewing) > measured
            or not reading <= reads or not viewing <= views
            or bool(reading) != bool(reads) or bool(viewing) != bool(views)):
        raise ValueError('Stack accesses disagree with required transfers')
    if fields == SCALAR_FIELDS:
        scalar_reading, _, near_scalars = row[len(STACK_FIELDS):]
        if scalar_reading > min(measured, near_scalars) or bool(scalar_reading) != bool(near_scalars):
            raise ValueError('Direct scalar loads disagree with measured visits')
    return key


def stack_counts(snapshot, routes):
    if 'stack_fields' not in snapshot and 'stack_rows' not in snapshot:
        return None
    fields = snapshot.get('stack_fields')
    if (fields not in (STACK_FIELDS, SCALAR_FIELDS) or routes is None
            or not isinstance(snapshot.get('stack_rows'), list)):
        raise ValueError('Incomplete stack access layout')
    counts = Counter()
    for row in snapshot['stack_rows']:
        key = validate_stack_row(row, routes, fields)
        if counts[key, 'measured']:
            raise ValueError('Duplicate stack access row')
        for field, n in zip(fields[3:], row[3:], strict=True):
            counts[key, field] = n
    return counts


OPERAND_FIELDS = ['site', 'target', 'tail', 'cursor', 'offset', 'bytes', 'kind', 'count']
OPERAND_KINDS = ('reads', 'views', 'scalars')


def operand_counts(snapshot, stack):
    """Match each sampled address and published instruction to the independent totals."""
    if 'operand_fields' not in snapshot and 'operand_rows' not in snapshot:
        return None
    if (stack is None or snapshot.get('operand_fields') != OPERAND_FIELDS
            or not isinstance(snapshot.get('operand_rows'), list)):
        raise ValueError('Incomplete stack operand layout')
    entries, combined = Counter(), Counter()
    for row in snapshot['operand_rows']:
        if (not isinstance(row, list) or len(row) != len(OPERAND_FIELDS)
                or any(type(v) is not int or v < 0 for v in row)):
            raise ValueError('Invalid stack operand row')
        *key, cursor, offset, width, kind, count = row
        item = tuple(row[:-1])
        if (not stack[tuple(key), 'measured'] or cursor > 0xffffffff or offset >= 68
                or not 1 <= width <= 0xffffffffffffffff or kind >= len(OPERAND_KINDS)
                or (kind == 2 and width > 4) or not count or item in entries):
            raise ValueError('Invalid or duplicate stack operand')
        entries[item] = count
        field = ('return_' if offset < 4 else 'near_') + OPERAND_KINDS[kind]
        combined[tuple(key), field] += count
    expected = Counter({key: n for key, n in stack.items() if key[1].startswith(('return_', 'near_'))})
    if combined != expected:
        raise ValueError('Stack operand counts disagree with measured accesses')
    return entries


def operand_report(entries):
    if entries is None:
        return {}
    return dict(stack_operands=dict(
        fields=OPERAND_FIELDS, rows=[[*key, n] for key, n in sorted(entries.items())],
        kinds=list(OPERAND_KINDS),
        scope='Offsets are byte starts relative to entry ESP. The instruction cursor can still '
              'name a previous operation. These samples alone cannot distinguish arguments from locals.'))


def observe_stack(frame, calls, summary):
    observe_registers(frame, calls, summary)
    rowset = frame.get('stack_accesses')
    if summary.setdefault('available', rowset is not None) != (rowset is not None):
        raise ValueError('Mixed stack coverage')
    if rowset is None:
        if 'stack_operands' in frame:
            raise ValueError('Stack operands without access counts')
        return
    if not isinstance(rowset, dict):
        raise ValueError('Invalid stack access summary')
    counts = stack_counts(dict(stack_fields=rowset.get('fields'), stack_rows=rowset.get('rows')), calls)
    if summary.setdefault('fields', rowset['fields']) != rowset['fields']:
        raise ValueError('Mixed direct scalar coverage')
    operands = frame.get('stack_operands')
    if summary.setdefault('operands_available', 'stack_operands' in frame) != ('stack_operands' in frame):
        raise ValueError('Mixed stack operand coverage')
    if 'stack_operands' in frame:
        if not isinstance(operands, dict) or operands.get('kinds') != list(OPERAND_KINDS):
            raise ValueError('Invalid stack operand summary')
        entries = operand_counts(dict(operand_fields=operands.get('fields'), operand_rows=operands.get('rows')), counts)
        summary.setdefault('operands', Counter()).update(entries)
    summary['totals'].update(counts)


def stack_report(sites, summary):
    if not summary.get('available'):
        return {}
    counts = summary['totals']
    fields = summary['fields']
    totals, rows = Counter(), []
    if any(key not in sites for key, _ in counts):
        raise ValueError('Stack access sites outside the combined dispatch report')
    for key, calls in sites.most_common():
        values = [counts[key, field] for field in fields[3:]]
        if values[0] > calls:
            raise ValueError('More measured stack visits than dispatcher entries')
        totals.update(dict(zip(fields[3:], values, strict=True)))
        rows.append([*key, calls, *values])
    totals['unmeasured'] = sum(sites.values()) - totals['measured']
    totals['near_sites'] = sum(bool(counts[key, 'reading'] or counts[key, 'viewing']) for key in sites)
    if fields == SCALAR_FIELDS:
        totals['scalar_sites'] = sum(bool(counts[key, 'scalar_reading']) for key in sites)
        totals['combined_sites'] = sum(any(counts[key, k] for k in ('reading', 'viewing', 'scalar_reading'))
                                       for key in sites)
    return dict(**register_report(summary.get('registers'), sites, summary.get('register_bytes'),
                                  summary.get('register_lanes')),
                **operand_report(summary.get('operands')),
                stack_accesses=dict(
        fields=fields[:3] + ['entries'] + fields[3:], rows=rows, totals=totals,
        scope='The innermost required transfer owns reads from its bank. Offsets 0–3 sample the entry '
              'ESP word. Offsets 4–67 may include inputs or caller locals. View grants do not imply a load. '
              + ('Instrumented direct scalar loads are separate. Larger instrumented copies count as reads. '
                 'Uninstrumented pointer loads are excluded.'
                 if fields == SCALAR_FIELDS else 'Reads using direct page pointers are excluded.')))


def nearby_accesses(snapshots, required, routes, delta):
    marks = [stack_counts(data, calls) for data, calls in zip(snapshots, required, strict=True)]
    if all(mark is None for mark in marks):
        return None
    if any(mark is None for mark in marks):
        raise ValueError('Stack collection changed during measurement')
    fields = snapshots[0]['stack_fields']
    if any(data['stack_fields'] != fields for data in snapshots):
        raise ValueError('Scalar stack layout changed during measurement')
    measured = delta(*marks)
    rows = []
    for key in sorted({key for key, _ in measured}):
        row = [*key, *(measured[key, name] for name in fields[3:])]
        validate_stack_row(row, routes, fields)
        rows.append(row)
    return dict(fields=fields, rows=rows,
                scope='Innermost required transfer on the same memory bank. Read attempts and view grants '
                      'starting in the entry ESP word or 16 following words. Includes possible locals. '
                      + ('Instrumented scalar fields have their own counts. Wider instrumented copies count '
                         'as reads. Uninstrumented pointer loads are excluded.'
                         if fields == SCALAR_FIELDS else 'Excludes inline page access and direct index loads.'))


def summarize_edges(edges, entries):
    units, owners, rows = {}, {}, []
    def ordinal(owner):
        if owner is None:
            return 0
        unit, *identity = owner
        return owners.setdefault((units.setdefault(unit, len(units)), *identity), len(owners)+1)

    children = {child for _, child in edges}
    if sum(edges.values()) != entries or any(p is not None and p not in children for p, _ in edges):
        raise ValueError('Incomplete caller accounting inside joined frame interval')
    for (parent, child), count in edges.most_common():
        rows.append([ordinal(parent), ordinal(child), count])
    return dict(scope='nearest enclosing instrumented scope on the same thread, zero denotes no such scope',
                units=list(units), owners=list(owners), fields=['parent_plus_one', 'child_plus_one', 'entries'],
                owner_fields=['unit', 'symbol', 'image', 'literal_sites', 'dynamic_forwarders'],
                rows=rows, entries=entries)


def frame_loop(before, after, final):
    """Count instrumented work on every thread between joined frame boundaries."""
    # Unit and row ordinals are local to each snapshot. A header can also
    # register the same source-qualified function from several translation units.
    counts = ('entries', 'body_entries', 'literal_statements', 'returns', 'unwinds',
              'returns_without_body', 'unwinds_without_body')
    events = counts[:3]
    def read(snapshot):
        report = analyze(snapshot)
        if snapshot['active_scopes'] or not report.get('frame_phases'):
            raise ValueError('Frame loop boundary is not quiescent or lacks phase data')
        owners = defaultdict(Counter)
        identities = []
        for values in snapshot['rows']:
            row = dict(zip(snapshot['row_fields'], values))
            identity = (tuple(snapshot['units'][row['unit']]), row['symbol'],
                        snapshot['image_names'][row['image']], row['literal_sites'], row['dynamic_forwarders'])
            if (not isinstance(identity[0][1], str) or not identity[0][1]
                    or any(type(n) is not int or n < 0 for n in identity[3:])):
                raise ValueError('Missing source pin or invalid execution owner metadata')
            identities.append(identity)
            owners[identity].update({field: row[field] for field in counts})
        marked = defaultdict(Counter)
        for index, phase, *values in snapshot['frame_rows']:
            name = snapshot['frame_phases'][phase]
            marked[identities[index], name].update(dict(zip(events, values)))
        links = Counter()
        for parent, child, count in snapshot.get('edge_rows', ()):
            links[identities[parent-1] if parent else None, identities[child-1]] += count
        paths = None
        if 'dispatch_link_rows' in snapshot:
            paths = Counter()
            for site, target, tail, outgoing, owner, n in snapshot['dispatch_link_rows']:
                identity = identities[owner-1] if owner else None
                paths[site, target, tail, outgoing, identity] += n
        return owners, marked, links, paths

    if len({'edge_rows' in snapshot for snapshot in (before, after, final)}) != 1:
        raise ValueError('Execution edge collection changed during measurement')
    start, early, start_links, start_paths = read(before)
    stop, late, stop_links, stop_paths = read(after)
    exit_rows, all_phases, exit_links, exit_paths = read(final)
    if not (set(before['frame_phases']) == set(after['frame_phases']) == set(final['frame_phases'])):
        raise ValueError('Frame phases changed during measurement')
    def delta(a, b, c):
        if any(a[key] > b[key] or b[key] > c[key] for key in a.keys() | b.keys() | c.keys()):
            raise ValueError('Frame loop counters decreased')
        return b - a

    # Phase marks also occur during map admission. Attribute each owner's
    # marks to the right interval before summing across owners or threads.
    def empty_phases():
        return {name: Counter(dict.fromkeys((*events, 'translated_statements'), 0))
                for name in final['frame_phases']}
    phases, outside = empty_phases(), empty_phases()
    marked = defaultdict(Counter)
    for tag in early.keys() | late.keys() | all_phases.keys():
        owner, name = tag
        inside = delta(early[tag], late[tag], all_phases[tag])
        marked[owner].update(inside)
        unit, symbol = owner[:2]
        service = native_service_observation(unit[0], unit[1], symbol)
        for phase, values in ((phases[name], inside), (outside[name], all_phases[tag] - inside)):
            phase.update(values)
            if not service:
                phase['translated_statements'] += values['literal_statements']

    # A body without a literal event can still hand off to another owner.
    # Preserve the actual sources once, including both hashes. Categories
    # overlap, so count the union separately and emit each owner only once.
    categories = {reason: dict(owners=0, entries=0, literal_statements=0)
                  for reason in ('unknown_image', 'no_literal_sites', 'dynamic_forwarders')}
    units, boundary_rows = {}, []
    boundary_entries = 0
    totals = Counter(dict.fromkeys(counts, 0))
    observed = Counter()
    translated = []
    unwinding = []
    for key in sorted(start.keys() | stop.keys() | marked.keys()):
        activity = delta(start[key], stop[key], exit_rows[key])
        if any(marked[key][field] > activity[field] for field in events):
            raise ValueError('Marked work exceeded its owner inside the frame loop')
        if not activity:
            continue
        # Both ends are quiescent. Every entry in the difference has
        # one matching return or unwind inside the interval.
        completed = activity['returns'] + activity['unwinds']
        bodies = completed - activity['returns_without_body'] - activity['unwinds_without_body']
        if (activity['entries'] != completed or activity['body_entries'] != bodies
                or activity['literal_statements'] < bodies or (not bodies and activity['literal_statements'])
                or activity['returns_without_body'] > activity['returns']
                or activity['unwinds_without_body'] > activity['unwinds']):
            raise ValueError('Incomplete activation inside the frame loop')
        totals.update(activity)
        unit, symbol, image, sites, forwarders = key
        # An unwind records a C++ exit from this owner. Count it here, before
        # filtering literal and forwarded bodies. One throw can cross several
        # owners, and a shared call count alone cannot identify the cause.
        if activity['unwinds']:
            unwinding.append(dict(source=unit[0], symbol=symbol, image=image,
                                  entries=activity['entries'], unwinds=activity['unwinds'],
                                  unwinds_without_body=activity['unwinds_without_body']))
        flags = dict(unknown_image=image == 'unknown', no_literal_sites=not sites,
                     dynamic_forwarders=bool(forwarders))
        if any(flags.values()):
            boundary_entries += activity['entries']
            for reason, present in flags.items():
                if present:
                    category = categories[reason]
                    category['owners'] += 1
                    category['entries'] += activity['entries']
                    category['literal_statements'] += activity['literal_statements']
            boundary_rows.append([units.setdefault(unit, len(units)), symbol, image, sites, forwarders,
                                  *(activity[field] for field in events)])
        if not activity['literal_statements']:
            continue
        if native_service_observation(unit[0], unit[1], symbol):
            observed.update(activity)
        else:
            translated.append(dict(source=unit[0], symbol=symbol, image=image, **activity))
    gaps = {field: totals[field] - sum(row[field] for row in phases.values()) for field in events}
    boundaries = dict(categories=categories, entries=boundary_entries,
                      units=list(units), rows=boundary_rows,
                      fields=['unit', 'symbol', 'image', 'literal_sites', 'dynamic_forwarders', *events])
    extra = {}
    if 'edge_rows' in final:
        active = delta(start_links, stop_links, exit_links)
        extra['callers'] = summarize_edges(active, totals['entries'])
        required = [required_counts(snapshot) for snapshot in (before, after, final)]
        if any(r is not None for r in required):
            if any(r is None for r in required):
                raise ValueError('Required-call collection changed during measurement')
            routes = delta(*required)
            extra['required_calls'] = dict(
                fields=final['required_fields'], entries=sum(routes.values()),
                rows=[[*k, n] for k, n in routes.most_common()])
            registers = [register_counts(data, calls)
                         for data, calls in zip((before, after, final), required, strict=True)]
            if any(r is not None for r in registers):
                if any(r is None for r in registers):
                    raise ValueError('Register collection changed during measurement')
                masks = [register_bytes(data, counts)
                         for data, counts in zip((before, after, final), registers, strict=True)]
                if any(row is not None for row in masks) and any(row is None for row in masks):
                    raise ValueError('Register byte collection changed during measurement')
                lanes = [register_lanes(data, counts, gp)
                         for data, counts, gp in zip((before, after, final), registers, masks, strict=True)]
                if any(row is not None for row in lanes) and any(row is None for row in lanes):
                    raise ValueError('Register lane collection changed during measurement')
                extra.update(register_report(delta(*registers), routes,
                                             delta(*masks) if masks[0] is not None else None,
                                             delta(*lanes) if lanes[0] is not None else None))
            paths = start_paths, stop_paths, exit_paths
            if any(row is not None for row in paths):
                if any(row is None for row in paths):
                    raise ValueError('Dispatcher link collection changed during measurement')
                extra['dispatch_links'] = summarize_dispatch_links(delta(*paths))
            stack = nearby_accesses((before, after, final), required, routes, delta)
            if stack is not None:
                extra['stack_accesses'] = stack
                operands = [operand_counts(data, stack_counts(data, calls))
                            for data, calls in zip((before, after, final), required, strict=True)]
                if any(rows is not None for rows in operands):
                    if any(rows is None for rows in operands):
                        raise ValueError('Stack operand collection changed during measurement')
                    extra.update(operand_report(delta(*operands)))
    return dict(scope='instrumented owners on all threads between joined frame boundaries', **extra,
                native_closure_proved=False, owner_boundaries=boundaries, unwind_owners=unwinding,
                phase_totals=phases, marked_outside_loop=outside,
                totals=dict(totals), native_service_observations=dict(observed),
                translated_statements=totals['literal_statements'] - observed['literal_statements'],
                unmarked=gaps, active_phases=sorted(phase for phase, row in phases.items() if row['entries']),
                translated_owners=sorted(translated, key=lambda x: (-x['literal_statements'], x['source'], x['symbol'])))


def analyze(data, *, phase_limit=16):
    if data.get('schema')!='native-execution-accounting-v1':raise ValueError('Unsupported execution report')
    if data.get('omitted_records'):raise ValueError('Runtime report omitted function records')
    if data.get('registration_failures'):raise ValueError('Runtime function registration failed')
    if data.get('orphan_literal_events'):raise ValueError('Literal instruction event has no live owning activation')
    fields=data['row_fields'];units=data['units'];images=data['image_names']
    totals=Counter();by_image=defaultdict(Counter);fallbacks=[];unresolved=[];native_observers=[];observer_totals=Counter()
    for values in data['rows']:
        if len(values)!=len(fields):raise ValueError('Execution row has wrong field count')
        row=dict(zip(fields,values));unit=units[row['unit']];image=images[row['image']]
        counts={key:row[key] for key in ('entries','body_entries','literal_statements','returns','unwinds',
                                        'returns_without_body','unwinds_without_body','active')}
        if any(not isinstance(value,int) or value<0 for value in counts.values()):raise ValueError('Invalid execution counter')
        if row['entries']!=row['returns']+row['unwinds']+row['active']:
            raise ValueError('Inconsistent or concurrently sampled activation counts')
        if not (row['body_entries']<=row['entries'] and row['literal_statements']>=row['body_entries'] and
                row['returns_without_body']<=row['returns'] and row['unwinds_without_body']<=row['unwinds']):
            raise ValueError('Inconsistent literal/return counter attribution')
        completed_body=row['returns']-row['returns_without_body']+row['unwinds']-row['unwinds_without_body']
        if not completed_body<=row['body_entries']<=completed_body+row['active']:
            raise ValueError('Body-entry ownership does not agree with completed activations')
        totals.update(counts);by_image[image].update(counts)
        identity=dict(source=unit[0],canonical_sha256=unit[1],input_sha256=unit[2],symbol=row['symbol'],image=image)
        if row['body_entries']:
            if native_service_observation(unit[0],unit[1],row['symbol']):native_observers.append({**identity,**counts});observer_totals.update(counts)
            else:fallbacks.append({**identity,**counts})
        if row['dynamic_forwarders'] or not row['literal_sites'] or image=='unknown' or row['active']:
            unresolved.append({**identity,'dynamic_forwarders':row['dynamic_forwarders'],'literal_sites':row['literal_sites'],'active':row['active']})
    if totals['active']!=data['active_scopes']:raise ValueError('Active scope total differs from report')
    validate_edges(data)
    calls = required_counts(data)
    dispatch_link_counts(data, calls)
    registers = register_counts(data, calls)
    register_lanes(data, registers, register_bytes(data, registers))
    operand_counts(data, stack_counts(data, calls))
    return dict(schema='native-execution-analysis-v1',totals=dict(totals),**frame_summary(data, limit=phase_limit),
        image_totals={key:dict(value) for key,value in sorted(by_image.items())},
        source_qualified_rows=len(data['rows']),units_entered=len(units),
        literal_fallback_rows=len(fallbacks),unresolved_rows=len(unresolved),
        native_service_observation_rows=len(native_observers),native_service_observation_totals=dict(observer_totals),
        native_service_observation_examples=native_observers[:30],
        top_literal_fallbacks=sorted(fallbacks,key=lambda row:-row['literal_statements'])[:60],
        unresolved_examples=unresolved[:30],native_closure_proved=False,
        limitations=['Completed returns without literal body sites prove that bounded route only, not whole native dependency closure.',
                     'Functions not entered, nonliteral native services and uninstrumented includes remain outside execution coverage.',
                     'body_entries records literal observation-site execution; nongenerated semantic observer boundaries must not be labeled translated emulation without source review.',
                     'Hash-qualified native service observation rows are reported separately; original counters/totals are unchanged and no dependency closure is inferred.',
                     'Dynamic instruction forwarders and bodies with no literal sites require separate ownership audit.',
                     'Accounting changes timing; use a separate non-accounted cohort for performance acceptance.'])


def decode_manifest(encoded):
    data=json.loads(encoded)
    if data.get('schema')=='native-execution-instrumentation-v1':
        return data
    if data.get('schema')!='native-execution-instrumentation-v2':
        raise ValueError('Unsupported alias receipt')
    columns=data.pop('function_columns')
    if (not isinstance(columns,list) or not all(isinstance(key,str) for key in columns)
            or len(set(columns))!=len(columns) or data['function_count']!=len(data['functions'])):
        raise ValueError('Invalid function columns or count')
    rows=[]
    for row in data['functions']:
        if (not isinstance(row,list) or len(row)!=len(columns)+1 or not isinstance(row[-1],dict)
                or row[-1].keys() & set(columns)):
            raise ValueError('Invalid function row')
        rows.append(dict(zip(columns,row[:-1],strict=True)) | row[-1])
    data.update(schema='native-execution-instrumentation-v1',functions=rows)
    return data


def coverage(directory,root):
    root=root.resolve();rows=[];units={};drift=[]
    for path in sorted(directory.rglob('*.execution.json')):
        data=decode_manifest(path.read_text())
        for unit in (data,*data.get('embedded_units',[])):
            canonical=root/unit['canonical_source']
            if not canonical.is_file() or digest(canonical)!=unit['canonical_sha256']:drift.append(unit['canonical_source'])
            row=dict(source=unit['canonical_source'],canonical_sha256=unit['canonical_sha256'],input_sha256=unit['input_sha256'],
                     output_sha256=unit['output_sha256'],function_count=unit['function_count'],literal_sites=unit['literal_sites'],
                     callback_image_scope=unit['callback_image_scope'],manifest_sha256=digest(path),
                     source_filename_scope=unit.get('source_filename_scope','generated'),
                     embedded_in=unit.get('embedded_in'),
                     dynamic_instruction_forwarders=sum(len(item['dynamic_instruction_forwarders']) for item in unit['functions']))
            units.setdefault(row['source'],row['function_count']);rows.append(row)
    if not rows:raise ValueError('No instrumentation manifests found')
    return dict(schema='native-execution-coverage-v1',canonical_units=len(units),
        instrumented_unit_scope='generated units plus configured nongenerated CPP literal owners and their embedded local headers',
        generated_filename_units=sum(name.endswith('_generated.cpp')for name in units),
        nongenerated_filename_units=sum(not name.endswith('_generated.cpp')for name in units),
        source_qualified_functions=sum(units.values()),alias_variants=len(rows),aliases=rows,
        canonical_source_drift=sorted(set(drift)),service_callbacks_replaced=False,
        native_admission_state_modified=False,game_compiled=False,runtime_execution_proved=False,native_closure_proved=False)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    group=parser.add_mutually_exclusive_group(required=True)
    group.add_argument('--runtime',type=Path);group.add_argument('--manifests',type=Path)
    parser.add_argument('--source-root',type=Path,default=Path(__file__).resolve().parents[1])
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    if args.runtime:
        report=analyze(load_metadata(args.runtime,max_bytes=1_048_576));report['runtime_report_sha256']=digest(args.runtime)
    else:report=coverage(args.manifests,args.source_root)
    encoded=json.dumps(report,indent=2,sort_keys=True)+'\n'
    if len(encoded.encode())>1_048_576:raise ValueError('Bounded accounting summary exceeds1MiB')
    args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(encoded)
    print(json.dumps({key:report[key] for key in ('schema','canonical_units','source_qualified_functions','alias_variants',
        'literal_fallback_rows','native_service_observation_rows','unresolved_rows','canonical_source_drift') if key in report}))
    return int(bool(report.get('canonical_source_drift')))


if __name__=='__main__':raise SystemExit(main())
