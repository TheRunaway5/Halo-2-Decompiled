#!/usr/bin/env python3
"""Verify vehicle motion setup and its native velocity child on host i386."""

import argparse
from collections import Counter
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import struct
import sys
from tempfile import TemporaryDirectory

from generate_physics_live_support_tu15 import complete_body
import native_body_velocity_frame_replacements as body_binding
import native_vehicle_contact_impulse_20ecf7_replacements as impulse_binding
import native_vehicle_contact_select_20f900_replacements as select_binding
import native_vehicle_motion_prologue_20e350_replacements as binding
import native_vehicle_velocity_bc200_replacements as velocity_binding
import native_wake_world_frame_replacements as wake_binding
import native_world_leaves_remap_sites as remaps
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from specialize_native_operands import specialize
from validate_native_vehicle_wheel_offset_20e414 import ROOT, SOURCE, run


HEADER = ROOT / 'src/physics/vehicles/native_tu15_vehicle_motion_prologue_20e350.hpp'
VELOCITY_SOURCE = ROOT / 'src/physics/vehicles/physics_vehicle_update_generated.cpp'
VELOCITY_HEADER = ROOT / 'src/physics/vehicles/native_tu15_vehicle_velocity_bc200.hpp'
FIXTURE = ROOT / 'tests/native_tu15_vehicle_motion_prologue_tests.cpp'
IMPULSE_HEADER = ROOT / 'src/physics/vehicles/native_tu15_vehicle_contact_impulse_20ecf7.hpp'
BODY_HEADER = ROOT / 'src/physics/runtime/native_tu15_body_velocity_frame.hpp'
PHANTOM_FORCE = ROOT / 'src/physics/physics_phantom_force_tu15_generated.cpp'
WORLD_SOURCE = ROOT / 'src/physics/runtime/physics_world_runtime_generated.cpp'
WAKE_HEADER = ROOT / 'src/physics/runtime/native_tu15_wake_world_frame.hpp'
DELTA = 0x4900
VELOCITY = 0xbc200


def original_sites(canonical, xbe):
    if sha256(xbe.read_bytes()).hexdigest() != NEW_PIN:
        raise ValueError('TU1.5 executable hash differs')
    code = _Code(Xbe(xbe), '.text')
    sites = [int(pc, 16) + DELTA for pc in re.findall(r'instruction_literal\(0x([0-9a-f]+)u\)',
                                                   binding.prepared(canonical))]
    if any(code.at(pc).address + code.at(pc).size != following for pc, following in zip(sites, [*sites[1:], 0x20e414])):
        raise ValueError('Vehicle setup does not cover complete original instructions')
    call = code.at(0x20e3b9)
    jump = code.at(0x20e3fe)
    if call.mnemonic != 'call' or call.operands[0].imm != VELOCITY or jump.mnemonic != 'jle' or jump.operands[0].imm != 0x20ea32:
        raise ValueError('Original vehicle velocity or wheel branch changed')
    child_sites = set().union(*(complete_body(code, pc).code for pc in (VELOCITY, 0x1d8c80, 0x1d8d80)))
    return set(sites), child_sites


def format_abi(fields):
    result = dict(fields)
    result['xmm'] = [''.join(f'{word:08x}' for word in reversed(lane)) for lane in result.pop('xmm_words')]
    result['eflags'] &= 0xcd5
    return result


def original_execution(native, entry_points, sites, scratch, xbe):
    keys = ('id', 'entry', 'exit_entry', 'return_address', 'initial_banks', 'unmapped_read_fault')
    cases = [{key: row[key] for key in keys if key in row}
             | {'entry_abi': format_abi(row['entry_abi']), 'exit': {}} for row in native]
    paired = dict(address_map={}, entries={f'{pc:x}': pc for pc in entry_points},
                  instruction_map={f'{pc:x}': pc for pc in sites})
    with (scratch / 'hardware.log').open('w+') as log:
        stdout = os.dup(1)
        try:
            sys.stdout.flush()
            os.dup2(log.fileno(), 1)
            return execute(dict(image='1.5', cases=cases), paired, scratch / 'original-hardware', xbe_path=xbe)
        except Exception:
            log.seek(0)
            print(log.read()[-4000:], file=sys.stderr)
            raise
        finally:
            os.dup2(stdout, 1)
            os.close(stdout)


def compare(native, original, sites, trace_entries):
    covered = set()
    joins = Counter()
    for actual, expected in zip(original['cases'], native, strict=True):
        exit_abi = dict(actual['exit'], fs_base=expected['exit']['fs_base'])
        exit_abi['eflags'] &= 0xcd5
        if exit_abi != format_abi(expected['exit']):
            want = format_abi(expected['exit'])
            changes = {k: (v, want[k]) for k, v in exit_abi.items() if want[k] != v}
            raise ValueError(f'Vehicle case {actual["id"]} ABI differs (original, native) {changes}')
        if actual['writes'] != expected['native_writes'] or actual['final_banks'] != expected['final_banks']:
            raise ValueError(f'Vehicle case {actual["id"]} ordered stores or retained state differ')
        if expected['entry'] in trace_entries and actual['instructions'] != expected['native_instructions']:
            raise ValueError(f'Vehicle case {actual["id"]} instruction observations differ')
        covered.update(actual['instructions'])
        joins[f'{actual["exit_entry"]:x}'] += 1
    if sites - covered:
        raise ValueError(f'Vehicle fixture missed sites {[hex(pc) for pc in sorted(sites - covered)]}')
    return dict(passed=True, cases=len(native), continuations=dict(joins),
                ordered_stores=sum(len(row['writes']) for row in original['cases']),
                original_sha256=original['original_sha256'], original_cpu=original['oracle_backend'],
                original_instruction_patches=original['original_instruction_patches'])


def contact_impulse_sites(canonical, xbe):
    image = Xbe(xbe)
    code = _Code(image, '.text')
    start, end = 0x20ecf7, 0x20ee92
    if (sha256(xbe.read_bytes()).hexdigest() != NEW_PIN or
            sha256(image.read(start, end - start)).hexdigest() != 'eaff0ede0959919a91187561d735067eb069cc3df8ae5b61d4fdd160f9c79104'):
        raise ValueError('Vehicle contact impulse original image or region differs')
    sites = [int(pc, 16) + DELTA for pc in re.findall(r'instruction_literal\(0x([0-9a-f]+)u\)',
                                                   impulse_binding.prepare(canonical))]
    if any(code.at(pc).address + code.at(pc).size != following for pc, following in zip(sites, [*sites[1:], end])):
        raise ValueError('Vehicle contact impulse region does not cover the original instructions')
    motion_types = (0x31d520, 0x31e2f0, 0x2e8cf0, 0x31dd70, 0x31edf0, 0x31ede0)
    tables = (0x41e458, 0x41e4d8, 0x41f360, 0x41f2e0, 0x41f1e0, 0x41f260)
    for kind, (entry, table) in enumerate(zip(motion_types, tables, strict=True), 2):
        if (image.read(entry, 6) != bytes((0xb8, kind, 0, 0, 0, 0xc3)) or
                int.from_bytes(image.read(table + 0x18, 4), 'little') != entry):
            raise ValueError(f'Vehicle motion getter {entry:x} changed')
    return set(sites), {entry + offset for entry in motion_types for offset in (0, 5)}


def trace_fixtures(binary, count, family, scratch):
    routes = tuple(f'{family}-{route}' for route in ('trace', 'remap', 'cursor'))
    fixtures = json.loads(run([binary, str(count), routes[0]], scratch))
    if json.loads(run([binary, str(count), routes[1]], scratch)) != fixtures:
        raise ValueError(f'Vehicle {family} remap differs from direct tracing')
    def data_only(rows):
        return [{key: value for key, value in row.items() if key != 'native_instructions'} for row in rows]
    if data_only(json.loads(run([binary, str(count), routes[2]], scratch))) != data_only(fixtures):
        raise ValueError(f'Vehicle {family} direct cursor differs from tracing')
    return fixtures, routes


def run_contact_impulse(args, binary, canonical, scratch):
    fixtures, routes = trace_fixtures(binary, 521, 'impulse', scratch)
    parent, children = contact_impulse_sites(canonical, args.xbe)
    original = original_execution(fixtures, (0x20ecf7,), parent | children, scratch, args.xbe)
    result = compare(fixtures, original, parent | children, {0x20ecf7})
    fault_count = sum('observed_read_fault' in row for row in original['cases'])
    if fault_count != 9 or not {0x1d92c0, 0x20ee92} <= {row['exit_entry'] for row in original['cases']}:
        raise ValueError('Vehicle contact impulse missed its positive, bypass or fault boundaries')
    return result | dict(parent_sites=len(parent), motion_type_sites=len(children), faults=fault_count,
                         routes=list(routes), velocity_boundary=0x1d92c0, supplied_callee_results=False)


def run_body_velocity(args, binary, canonical, scratch):
    fixtures, routes = trace_fixtures(binary, 520, 'delivery', scratch)
    image = Xbe(args.xbe)
    code = _Code(image, '.text')
    sizes = (42, 41, 10, 18, 4)
    sites = set()
    for entry, size in zip(body_binding.OWNERS, sizes, strict=True):
        body = complete_body(code, int(entry, 16)).code
        if len(body) != size:
            raise ValueError(f'Unexpected live body-velocity owner CFG {entry}')
        sites.update(body)
    for table in (0x41e458, 0x41e4d8, 0x41f360, 0x41f2e0, 0x41f1e0, 0x41f260):
        if int.from_bytes(image.read(table + 0x50, 4), 'little') != 0x3239f0:
            raise ValueError(f'Original body velocity virtual changed for {table:x}')
    parent, children = contact_impulse_sites(canonical, args.xbe)
    entries = (0x1d92c0, 0x315cc0, 0x20ecf7)
    original = original_execution(fixtures, entries, sites | parent | children, scratch, args.xbe)
    result = compare(fixtures, original, sites | parent | children, set(entries))
    faults = sum('observed_read_fault' in row for row in original['cases'])
    applied = Counter(f'{row["entry"]:x}' for row in original['cases'] if 0x3239f7 in row['instructions'])
    joins = {row['exit_entry'] for row in original['cases']}
    if faults != 6 or not {0x3165d0, 0x316d40, 0x20ee92, 0x100f000} <= joins or set(applied) != {'1d92c0', '20ecf7'}:
        raise ValueError('Body velocity missed an application, fault, wake or return boundary')
    return result | dict(body_sites=len(sites), composed_contact_sites=len(parent) + len(children), faults=faults,
                         actual_velocity_writes=dict(applied), routes=list(routes), supplied_callee_results=False,
                         linked_body_velocity_dispatch=bool(args.linked_fixture),
                         body_velocity_bindings=list(body_binding.OWNERS))


def retained_pages(fixture):
    pages = {}
    for bank in fixture['initial_banks']:
        address = bank['address']
        raw = bytes.fromhex(bank['hex'])
        for start in range(address & ~0xfff, address + len(raw), 4096):
            first, end = max(start, address), min(start + 4096, address + len(raw))
            page = pages.setdefault(start, bytearray(4096))
            page[first - start:end - start] = raw[first - address:end - address]
    return fixture | {'initial_banks': [dict(address=address, hex=page.hex()) for address, page in sorted(pages.items())]}


def deleted_body_queue_seeds(image):
    import native_body_deletion_listener_inputs_tu15 as listener

    # Use each original full-queue shape at one rounding mode.
    for fixture in listener.listener_fixtures(image, 0)[:12]:
        if fixture['exit_entry'] == 0x2e3250:
            yield retained_pages(fixture)


def linked_wake_growth_inputs(args, stage, image, code, fixtures):
    import native_havok_primary_pool_inputs_tu15 as pool

    initialized, _ = pool.initialize(stage / 'original-boot-pool', args.xbe, image, code)
    seeds = [row for row in fixtures if row['exit_entry'] == 0x2e3250]
    if len(seeds) != 10 or {row['entry'] for row in seeds} != {0x316d40, 0x1d92c0, 0x20ecf7}:
        raise ValueError('Wake growth requires activation, body velocity and contact impulse entry fixtures')
    seeds.extend(deleted_body_queue_seeds(image))

    plans = []
    for seed in seeds:
        banks = {bank['address']: bytearray.fromhex(bank['hex']) for bank in seed['initial_banks']}
        # The enclosing velocity and impulse fixtures take their World from
        # the attached Havok body, while direct activation receives ECX.
        receiver = (seed['entry_abi']['gp'][1] if seed['entry'] in (0x316d40, 0x2815f0)
                    else pool.read_word(0x60022008, banks))
        header = receiver + 8
        count = pool.read_word(header + 4, banks)
        plans.append((seed, header, banks, count))
    requests = [pool.fixture(i, pool.ALLOCATE, initialized, (count * 4, 0x12), pool.ALLOCATOR)
                for i, (_, _, _, count) in enumerate(plans) if count]
    allocations = pool.hardware(stage / 'original-previous-arrays', args.xbe, code, requests,
                                (pool.ALLOCATE, pool.POOL_ALLOCATE), (pool.ALLOCATE,))
    primary_arrays = {row['id']: row for row in allocations}
    listener, count = next((i, count) for i, (seed, _, _, count) in enumerate(plans)
                           if seed['entry'] == 0x2815f0 and count)
    globals_page = 0x486000
    fixed_heap = initialized | {globals_page: bytearray(initialized[globals_page]),
                                0x232000: image.read(0x232000, 4096)}
    struct.pack_into('<I', fixed_heap[globals_page], 0x64, 1)
    request = pool.fixture(listener, pool.ALLOCATE, fixed_heap, (count * 4, 0x12), pool.ALLOCATOR)
    fixed_array, = pool.hardware(stage / 'original-fixed-heap-array', args.xbe, code, [request],
                                 (pool.ALLOCATE, 0x232d00, 0x232ad0, 0x232d30), (pool.ALLOCATE,))
    if 0x232ad0 not in fixed_array['instructions']:
        raise ValueError('Original sized allocator did not reach the boot fixed heap')

    cases = []
    for i, (seed, header, original_banks, count) in enumerate(plans):
        previous_arrays = [('borrowed', None)]
        if count:
            previous_arrays.append(('primary_pool', primary_arrays[i]))
        if i == listener:
            previous_arrays.append(('fixed_heap', fixed_array))
        for previous_heap, allocation in previous_arrays:
            banks = {address: bytearray(raw) for address, raw in original_banks.items()}
            heap = pool.retained(allocation) if allocation else initialized
            if allocation:
                heap.pop(pool.STACK & ~0xfff)
            if previous_heap == 'fixed_heap':
                # Restore the game's post-boot selector so the new array
                # comes from the primary pool while sized release uses its address.
                struct.pack_into('<I', heap[globals_page], 0x64, 2)
                if pool.read_word(pool.HEAP + 0x20, heap) != 1:
                    raise ValueError('Original fixed-heap array did not occupy one ledger slot')
            if banks.keys() & heap.keys():
                raise ValueError('Boot pool intersects the authored wake state')
            banks.update(heap)
            if allocation:
                old_data = pool.read_word(header, banks)
                old_start = old_data & ~0xfff
                pointer = allocation['exit']['gp'][0]
                before = bytearray(banks[pool.HEAP])
                offset = pointer - pool.HEAP
                before[offset:offset + 4 * count] = banks[old_start][old_data - old_start:old_data - old_start + 4 * count]
                banks[pool.HEAP] = before
                header_page = header & ~0xfff
                struct.pack_into('<III', banks[header_page], header - header_page, pointer, count, count)
            pages = [dict(address=start + offset, hex=raw[offset:offset + 4096].hex())
                     for start, raw in sorted(banks.items()) for offset in range(0, len(raw), 4096)]
            continuation = 0x20ee92 if seed['entry'] == 0x20ecf7 else seed['return_address']
            cases.append(dict(id=len(cases), entry=seed['entry'], exit_entry=continuation, array_header=header,
                              return_address=seed['return_address'], initial_banks=pages, entry_abi=seed['entry_abi'],
                              initial_count=count, previous_heap=previous_heap))
    return cases


def run_linked_world_fixtures(binary, stage, cases):
    before, after = stage / 'world-before.json', stage / 'world-after.json'
    before.write_text(json.dumps(cases))
    log = run([binary, 'linked-world-fixture', before, after], stage)
    if not after.is_file():
        raise ValueError(f'Linked World did not write its fixture report\n{log[-1400:]}')
    return json.loads(after.read_text())


def run_linked_wake_growth(args, binary, scratch, image, code, fixtures, caller_sites):
    import native_havok_primary_pool_inputs_tu15 as pool

    stage = scratch / 'linked-wake-growth'
    stage.mkdir()
    cases = linked_wake_growth_inputs(args, stage, image, code, fixtures)
    native = run_linked_world_fixtures(binary, stage, cases)
    allocator_owners = (0x2e3250, 0x2e2e30, pool.ALLOCATE, pool.POOL_ALLOCATE, 0x149e00, 0x233420, 0x232d20, 0x232c80)
    sites = caller_sites | set().union(*(complete_body(code, owner).code for owner in (*allocator_owners, 0x2815f0)))
    original = original_execution(native, {row['entry'] for row in cases}, sites, stage, args.xbe)
    result = compare(native, original, set(), set())

    frees = Counter()
    for case, row in zip(cases, original['cases'], strict=True):
        steps = (0x28161b, 0x281623) if case['entry'] == 0x2815f0 else (0x316d5f, 0x316d97)
        if any(site not in row['instructions'] for site in steps):
            raise ValueError('Linked World growth missed the growth return or array publication')
        header = case['array_header']
        banks = pool.retained(row)
        released = Counter({heap: sum(store['instruction'] == pc for store in row['writes'])
                            for heap, pc in (('primary_pool', 0x233470), ('fixed_heap', 0x232cf3))})
        expected_release = Counter([case['previous_heap']]) if case['previous_heap'] != 'borrowed' else Counter()
        if +released != expected_release:
            raise ValueError('Linked World growth missed the original previous-array release')
        if released['fixed_heap'] and pool.read_word(pool.HEAP + 0x20, banks) != 0:
            raise ValueError('Linked World growth left the previous fixed-heap array in the ledger')
        frees.update(released)
        count, capacity = case['initial_count'], max(case['initial_count'] * 2, 1)
        data = pool.read_word(header, banks)
        if (not pool.HEAP <= data < pool.HEAP + 0x106000 or
                pool.read_word(header + 4, banks) != count + 1 or pool.read_word(header + 8, banks) != capacity):
            raise ValueError('Linked World did not complete the original list growth and append')
    return result | dict(native_array_allocations=len(native), native_pool_allocations=len(native),
                         previous_array_frees=frees.total(), previous_array_frees_by_heap=dict(frees),
                         entry_cases=dict(Counter(f'{row["entry"]:x}' for row in cases)),
                         selected_image_world_dispatch=True, literal_service_cursor=True,
                         checked_return_abi_and_ordered_writes=True)


def entity_listener_motion_fixtures(base, fixtures):
    import native_body_deletion_listener_inputs_tu15 as listener
    import native_havok_primary_pool_inputs_tu15 as pool

    for fixture in fixtures:
        parent = {bank['address']: bytearray.fromhex(bank['hex']) for bank in base['initial_banks']}
        child = {bank['address']: bytearray.fromhex(bank['hex']) for bank in fixture['initial_banks']}
        child.pop(pool.STACK & ~0xfff)
        body = parent[listener.BODY]
        body[0x30:0x38] = child.pop(listener.BODY)[0x30:0x38]
        struct.pack_into('<I', body, 0x38, 0x80000003)
        records = pool.read_word(listener.BODY + 0x7c, parent)
        struct.pack_into('<III', parent[records], 0, listener.LISTENER, 0, 0)
        table = child.pop(listener.ACTUAL_TABLE)
        if parent[listener.ACTUAL_TABLE] != table[:len(parent[listener.ACTUAL_TABLE])] or parent.keys() & child.keys():
            raise ValueError('Entity listener input intersects the retained teardown state')
        parent.update(child)
        yield base | dict(exit_entry=base['return_address'], transformed=fixture['transformed'],
                          expected_motion=fixture['expected_motion'],
                          initial_banks=[dict(address=address, hex=raw.hex()) for address, raw in sorted(parent.items())])


def body_teardown_sites(code, teardown):
    owners = (*teardown.OWNERS, *teardown.MOTION_DESTRUCTORS, *teardown.TYPE_GETTERS,
              teardown.ATTACHED_MOTION, 0x283450, 0x2e4d60, *teardown.lock_inputs.CALL_GRAPH,
              *teardown.lock_inputs.GROWTH_ALLOCATION_OWNERS)
    return set().union(*(complete_body(code, owner).code for owner in set(owners)))


def run_linked_listener_motion(args, binary, scratch, image, code):
    import native_body_deletion_listener_inputs_tu15 as listener
    import native_havok_primary_pool_inputs_tu15 as pool
    import validate_native_body_destruction_frame_tu15 as teardown

    stage = scratch / 'linked-listener-motion'
    stage.mkdir()
    listener_fixtures = list(listener.listener_motion_fixtures(image))
    entity_base = next(row for row in teardown.entity_fixtures(image, 0)
                       if row['entry'] == 0x315fa0 and row['exit_entry'] == listener.ENTRY)
    entity_fixtures = list(entity_listener_motion_fixtures(entity_base, listener_fixtures[:8]))
    cases = [retained_pages(fixture | {'id': index})
             for index, fixture in enumerate(listener_fixtures + entity_fixtures)]
    native = run_linked_world_fixtures(binary, stage, cases)
    owners = (0x2815f0, 0x1d7260, 0x1d8b20, 0x1d8b90, 0x2e4650, 0x2e44d0)
    sites = body_teardown_sites(code, teardown) | set().union(*(complete_body(code, owner).code for owner in owners))
    original = original_execution(native, {listener.ENTRY, 0x315fa0}, sites, stage, args.xbe)
    branches = Counter()
    for case, row in zip(cases, original['cases'], strict=True):
        checkpoints = (0x281688, 0x1d7260, 0x1d8b20)
        expected_transform = (0x1d8b90, 0x2e4650, 0x2e44d0) if case['transformed'] else ()
        counts = Counter(row['instructions'])
        if any(counts[pc] != 2 for pc in (*checkpoints, *expected_transform)):
            raise ValueError('Original listener did not return from its two motion snapshots')
        if counts[listener.ENTRY] != 1 or counts[0x315400] != (case['entry'] == 0x315fa0):
            raise ValueError('Original teardown missed the virtual listener or world-object destruction')
        if any(counts[pc] != 1 for pc in (0x1d7295, 0x1d72c2)):
            raise ValueError('Original listener missed a moving or motionless velocity path')
        banks = pool.retained(row)
        for expected in case['expected_motion']:
            words = [pool.read_word(expected['address'] + offset, banks) for offset in range(0, 36, 4)]
            if struct.pack('<9I', *words).hex() != expected['hex']:
                raise ValueError('Original listener published an unexpected body motion vector')
        branches.update({pc: counts[pc] for pc in owners})
    result = compare(native, original, set(), set())
    return result | dict(native_position_queries=branches[0x1d8b20], native_transform_compositions=branches[0x2e4650],
                         original_owner_entries={f'{pc:x}': count for pc, count in branches.items()},
                         transformed_cases=sum(row['transformed'] for row in cases),
                         complete_entity_destructions=len(entity_fixtures),
                         supplied_callee_results=False)


def check_havok_survivor(read_word, banks, heap, remaining, survivor, payload):
    base, end, count = (read_word(heap + offset, banks) for offset in (0x18, 0x1c, 0x20))
    ledger = [base + read_word(base + end - 8 * (i + 1), banks) for i in range(remaining)]
    if count != remaining or survivor not in ledger:
        raise ValueError(f'Original heap {heap:x} did not preserve its surviving ledger')
    words = [read_word(survivor + offset, banks) for offset in range(0, 32, 4)]
    if struct.pack('<8I', *words).hex() != payload:
        raise ValueError(f'Original heap {heap:x} changed its surviving allocation')


def run_linked_nonprimary_heap_destruction(args, binary, scratch, image, code):
    import native_havok_primary_pool_inputs_tu15 as pool
    import validate_native_body_destruction_frame_tu15 as teardown

    stage = scratch / 'linked-nonprimary-heap-destruction'
    stage.mkdir()
    initialized, _ = pool.initialize(stage / 'original-boot', args.xbe, image, code)
    seeds, array_sizes = teardown.owned_body_fixtures(args, stage, image, code, 0, initialized, fixed_heap=True)
    secondary_seeds, secondary_sizes = teardown.secondary_array_body_fixtures(args, stage, image, code, seeds)
    cases = [retained_pages(seed) for seed in seeds + secondary_seeds]
    native = run_linked_world_fixtures(binary, stage, cases)
    release_sites = set().union(*(complete_body(code, owner).code for owner in (0x232d20, 0x232c80)))
    original = original_execution(native, {0x31b610}, body_teardown_sites(code, teardown) | release_sites, stage, args.xbe)
    compaction_stores = 0
    fixed_releases, secondary_releases = 0, 0
    for case, returned in zip(cases, original['cases'], strict=True):
        entry_counts = Counter(returned['instructions'])
        fixed = case['fixed_heap_releases']
        secondary = case.get('secondary_heap_releases', 0)
        expected = fixed + secondary
        if any(entry_counts[owner] != expected for owner in (0x149e00, 0x232d20, 0x232c80, 0x232cf3)):
            raise ValueError('Original body, motion or array did not return through main-heap release')
        if entry_counts[0x149e50] != secondary or entry_counts[0x149e64] != secondary:
            raise ValueError('Original sized release did not select the expected fixed and secondary heaps')
        banks = pool.retained(returned)
        survivors = [('fixed', pool.HEAP, 4 - fixed)]
        if secondary:
            survivors.append(('secondary', case['secondary_heap'], 1))
        for name, heap, remaining in survivors:
            check_havok_survivor(pool.read_word, banks, heap, remaining, case[f'{name}_heap_survivor'],
                                 case[f'{name}_heap_payload'])
        copies = entry_counts[0x232cd6] + entry_counts[0x232cde]
        if copies == 0:
            raise ValueError('Fixed-heap teardown did not exercise ledger compaction')
        compaction_stores += copies
        fixed_releases += fixed
        secondary_releases += secondary
    result = compare(native, original, set(), set())
    return result | dict(native_fixed_heap_releases=fixed_releases, native_secondary_heap_releases=secondary_releases,
                         ledger_compaction_stores=compaction_stores, checked_surviving_payloads=len(cases) + len(secondary_sizes),
                         fixed_array_sizes=array_sizes, secondary_array_sizes=secondary_sizes)


def run_linked_fixed_policies_and_shapes(args, binary, scratch, image, code):
    import native_havok_primary_pool_inputs_tu15 as pool
    import validate_native_body_destruction_frame_tu15 as teardown

    stage = scratch / 'linked-fixed-policies-and-shapes'
    stage.mkdir()
    initialized, _ = pool.initialize(stage / 'original-boot', args.xbe, image, code)
    policies = teardown.fixed_lock_policy_fixtures(args, stage, image, code, initialized)
    shapes = teardown.fixed_transform_shape_fixtures(args, stage, image, code, initialized, len(policies))
    cases = [retained_pages(seed) for seed in policies + shapes]
    native = run_linked_world_fixtures(binary, stage, cases)
    sites = set().union(*(complete_body(code, owner).code for owner in (0x232ac0, 0x232c80, 0x232d20)))
    original = original_execution(native, {0x1d9c80, 0x2e6000}, body_teardown_sites(code, teardown) | sites, stage, args.xbe)
    for case, row in zip(cases, original['cases'], strict=True):
        counts = Counter(row['instructions'])
        banks = pool.retained(row)
        if case['entry'] == 0x2e6000:
            refs = case['child_references']
            if (any(counts[entry] != 1 for entry in (0x149e00, 0x232d20, 0x232cf3)) or
                    counts[0x2e4d60] != (refs == 0) or pool.read_word(pool.HEAP + 0x20, banks) != 0 or
                    pool.read_word(case['shape_child'] + 4, banks) >> 16 != refs):
                raise ValueError('Original transform shape missed its child or fixed-heap release path')
            continue
        if (any(counts[entry] != 1 for entry in (0x149c8b, 0x232ac0, 0x149e00, 0x232d20)) or
                counts[0x232c80] != 2 or counts[0x232cf3] != 2):
            raise ValueError('Original registered policy missed its raw or sized fixed-heap release')
        check_havok_survivor(pool.read_word, banks, pool.HEAP, 1, case['fixed_heap_survivor'], case['fixed_heap_payload'])
        if pool.read_word(teardown.lock_inputs.REGISTRY_OBJECT + 12, banks) != case['surviving_lock_entries']:
            raise ValueError('Original policy deletion did not unregister only the destroyed policy')
    return compare(native, original, set(), set()) | dict(native_raw_name_releases=len(policies),
                                                           native_sized_policy_releases=len(policies),
                                                           native_sized_shape_releases=len(shapes))


def lock_name_pointer(banks, lock, read_word, obj):
    table = read_word(lock.REGISTRY_OBJECT + 8, banks)
    capacity = read_word(lock.REGISTRY_OBJECT + 16, banks) + 1
    return next((read_word(table + 4 * (capacity + index), banks) for index in range(capacity)
                 if read_word(table + 4 * index, banks) == obj), 0)


def run_linked_lock_names(args, binary, scratch, image, code):
    import native_havok_primary_pool_inputs_tu15 as pool
    import validate_native_body_destruction_frame_tu15 as teardown

    stage = scratch / 'linked-lock-names'
    stage.mkdir()
    lock = teardown.lock_inputs
    initialized, _ = pool.initialize(stage / 'original-boot', args.xbe, image, code)
    fixed = teardown.fixed_heap_inputs(initialized, image)
    secondary, = teardown.boot_secondary_heap(args, stage / 'secondary-heap-boot', image, code, [fixed])
    heaps = dict(fixed=fixed, primary=initialized, secondary=secondary)
    cases = [retained_pages(seed) for seed in teardown.lock_name_fixtures(args, stage, code, heaps)]
    installed = run_linked_world_fixtures(binary, stage, cases)
    heap_owners = (0x149bf0, 0x233160, 0x233250, 0x232aa0, 0x232ad0, 0x232d30, 0x232ac0, 0x232c80)
    sites = body_teardown_sites(code, teardown) | set().union(*(complete_body(code, owner).code for owner in heap_owners))
    reference = original_execution(installed, {lock.LOCK}, sites, stage, args.xbe)
    install_result = compare(installed, reference, set(), set())

    removals = []
    branches = Counter()
    for case, native, original in zip(cases, installed, reference['cases'], strict=True):
        banks = pool.retained(native)
        obj = case['entry_abi']['gp'][1]
        name = lock_name_pointer(banks, lock, pool.read_word, obj)
        payload = bytes.fromhex(case['expected_text'])
        if not name or pool.read_word(lock.REGISTRY_OBJECT + 12, banks) != 3:
            raise ValueError('World lock did not publish the new name')
        copied = bytes(banks[address & ~0xfff][address & 0xfff] for address in range(name, name + len(payload)))
        if copied != payload:
            raise ValueError('World lock did not copy the original name bytes')
        counts = Counter(original['instructions'])
        heap = case['lock_heap']
        if (counts[0x149bf0] != 1 or counts[0x149c40] != case['replacing'] or
                counts[0x149c3c] != (heap == 'fixed') or counts[0x149c1c] != (heap == 'secondary') or
                counts[0x23340c] != (heap == 'secondary')):
            raise ValueError('Original lock registration did not exercise the intended allocator path')
        branches[heap] += 1
        removal = pool.fixture(case['id'], lock.LOCK, banks, (0,), obj)
        removals.append(removal | dict(lock_heap=heap, raw_heap_releases=int(heap != 'primary')))

    removal_stage = stage / 'registered-removal'
    removal_stage.mkdir()
    removed = run_linked_world_fixtures(binary, removal_stage, removals)
    reference = original_execution(removed, {lock.LOCK}, sites, removal_stage, args.xbe)
    removal_result = compare(removed, reference, set(), set())
    for case, row in zip(removals, reference['cases'], strict=True):
        banks = pool.retained(row)
        if (pool.read_word(lock.REGISTRY_OBJECT + 12, banks) != 2 or
                lock_name_pointer(banks, lock, pool.read_word, case['entry_abi']['gp'][1])):
            raise ValueError('World lock removal did not preserve only the unrelated registry entries')
        counts = Counter(row['instructions'])
        raw = case['raw_heap_releases']
        if counts[0x149c40] != 1 or counts[0x232ac0] != raw or counts[0x233470] != 1 - raw:
            raise ValueError('Original lock removal did not reclaim the name from the selected heap')
    typed_release = run_linked_typed_lock_release(args, binary, stage, initialized, removals, reference, sites)
    default_heap = run_linked_default_heap_lock_release(args, binary, stage, code, removals, sites)
    table_growth = run_linked_lock_table_growth(args, binary, stage, code, heaps, sites)
    return dict(passed=True, cases=len(cases) + len(removals) + table_growth['cases'] + default_heap['cases'],
                heap_cases=dict(branches), initialized_default_heap=default_heap,
                insertion_and_replacement=install_result, removal=removal_result,
                table_growth=table_growth, typed_release=typed_release,
                linked_phantom_world=True, supplied_callee_results=False)


def run_linked_typed_lock_release(args, binary, scratch, initialized, removals, reference, sites):
    import native_havok_primary_pool_inputs_tu15 as pool
    import native_havok_base_lock_inputs_tu15 as lock

    stage = scratch / 'typed-release'
    stage.mkdir()
    absent, obj, _ = lock.declare_registry(0, initialized, False, 0, 2)
    cases = [pool.fixture(len(removals), lock.LOCK, absent, (0,), obj)]
    primary_case = next(case for case in removals if case['lock_heap'] == 'primary')
    original_data = {bank['address']: bytearray.fromhex(bank['hex']) for bank in primary_case['initial_banks']}
    name = lock_name_pointer(original_data, lock, pool.read_word, primary_case['entry_abi']['gp'][1])
    for index in range(24):
        banks, obj, _ = lock.declare_registry(index, original_data, True, name, 1 + index % 4)
        cases.append(pool.fixture(len(removals) + len(cases), lock.LOCK, banks, (0,), obj))
    extra = [retained_pages(case) for case in cases]
    extra_reference = original_execution(extra, {lock.LOCK}, sites, stage, args.xbe)
    typed = [case | dict(typed_lock_release=True) for case in (*removals, *extra)]
    native = run_linked_world_fixtures(binary, stage, typed)
    original = reference['cases'] + extra_reference['cases']
    result = compare_typed_lock_release(native, original, pool.STACK & ~0xfff)
    moves = sum(row['instructions'].count(0x2e34b2) for row in original)
    if not moves:
        raise ValueError('Typed World lock release missed collision-cluster relocation')
    return result | dict(collision_cluster_moves=moves)


def compare_typed_lock_release(native, original, stack):
    ordered_stores = 0
    for got, want in zip(native, original, strict=True):
        stores = [w for w in got['native_writes'] if w['address'] & ~0xfff != stack]
        expected = [w for w in want['writes'] if w['address'] & ~0xfff != stack]
        visible = [b for b in got['final_banks'] if b['address'] != stack]
        if stores != expected or visible != [b for b in want['final_banks'] if b['address'] != stack]:
            raise ValueError(f'Typed World lock release differs from the original DATA in case {got["id"]}')
        ordered_stores += len(stores)
    return dict(passed=True, cases=len(native), ordered_persistent_stores=ordered_stores,
                excluded_private_stack=True)


def run_linked_default_heap_lock_release(args, binary, scratch, code, removals, sites):
    import native_havok_primary_pool_inputs_tu15 as pool
    import native_havok_base_lock_inputs_tu15 as lock

    stage = scratch / 'initialized-default-heap'
    stage.mkdir()
    cases = []
    for removal in removals:
        if removal['lock_heap'] != 'secondary':
            continue
        banks = {bank['address']: bytearray.fromhex(bank['hex']) for bank in removal['initial_banks']}
        secondary = pool.read_word(0x486070, banks)
        fixed = pool.read_word(0x486068, banks)
        # Keep the original-booted ledger and name. Declare its published
        # default selector and let the original release choose the fallback.
        struct.pack_into('<II', banks[0x486000], 0x70, fixed, secondary)
        case = pool.fixture(len(cases), lock.LOCK, banks, (0,), removal['entry_abi']['gp'][1])
        cases.append(case | dict(lock_heap='default', raw_heap_releases=1, expected_default_heap_lookups=1))
    if len(cases) != 2:
        raise ValueError('Expected two original-backed initialized default-heap lock releases')

    native = run_linked_world_fixtures(binary, stage, cases)
    sites = sites | complete_body(code, 0x149930).code.keys()
    reference = original_execution(native, {lock.LOCK}, sites, stage, args.xbe)
    for case, row in zip(cases, reference['cases'], strict=True):
        counts = Counter(row['instructions'])
        banks = pool.retained(row)
        if any(counts[pc] != 1 for pc in (0x149ca8, 0x149930, 0x149ac6, 0x232ac0, 0x232cf3)):
            raise ValueError('Original release missed the initialized default-heap path')
        if (pool.read_word(lock.REGISTRY_OBJECT + 12, banks) != 2 or
                lock_name_pointer(banks, lock, pool.read_word, case['entry_abi']['gp'][1])):
            raise ValueError('Default-heap release did not unregister only the destroyed name')
    abi_result = compare(native, reference, set(), set())
    typed = run_linked_world_fixtures(binary, stage, [
        case | dict(typed_lock_release=True) for case in cases])
    return abi_result | dict(typed_release=compare_typed_lock_release(
        typed, reference['cases'], pool.STACK & ~0xfff), declared_heap_selectors=True)


def run_linked_lock_table_growth(args, binary, scratch, code, heaps, sites):
    import native_havok_primary_pool_inputs_tu15 as pool
    import validate_native_body_destruction_frame_tu15 as teardown

    stage = scratch / 'table-growth'
    stage.mkdir()
    lock = teardown.lock_inputs
    cases = [retained_pages(seed) for seed in teardown.lock_table_growth_fixtures(args, stage, code, heaps)]
    native = run_linked_world_fixtures(binary, stage, cases)
    sized_owners = (0x232d00, 0x232d20)
    sites = sites | set().union(*(complete_body(code, owner).code for owner in sized_owners))
    reference = original_execution(native, {lock.LOCK}, sites, stage, args.xbe)
    for case, row in zip(cases, reference['cases'], strict=True):
        counts = Counter(row['instructions'])
        heap = case['lock_table_heap']
        secondary = heap == 'secondary'
        main_heap = heap != 'primary'
        if (any(counts[pc] != 1 for pc in (lock.GROW, 0x149da0, 0x149bf0, 0x149e00)) or
                counts[0x232cf3] != main_heap or counts[0x233470] != (not main_heap) or
                counts[0x149dcd] != secondary or counts[0x23340c] != secondary):
            raise ValueError('Original lock-table growth missed allocation or previous-table release')
        banks = pool.retained(row)
        old_capacity = case['old_lock_capacity']
        new_capacity = old_capacity * 2
        new_table = pool.read_word(lock.REGISTRY_OBJECT + 8, banks)
        if (new_table == case['old_table'] or
                pool.read_word(lock.REGISTRY_OBJECT + 12, banks) != old_capacity // 2 + 1 or
                pool.read_word(lock.REGISTRY_OBJECT + 16, banks) != new_capacity - 1):
            raise ValueError('Original lock-table growth did not publish the expanded registry')
        if secondary:
            base = teardown.SECONDARY_HEAP_BASE
            if (not base <= new_table < base + len(heaps[heap][base]) - new_capacity * 8 or
                    pool.read_word(teardown.SECONDARY_HEAP_ADDRESS + 0x20, banks) != 1):
                raise ValueError('Original registry did not replace its secondary allocation')
            members = {}
            for index in range(new_capacity):
                key = pool.read_word(new_table + index * 4, banks)
                if key:
                    members[key] = pool.read_word(new_table + (new_capacity + index) * 4, banks)
            for index in range(old_capacity // 2):
                if members.get(0x61100000 + index * 16) != lock.STRINGS + (index % 4) * 0x20:
                    raise ValueError('Original registry lost an existing secondary table member')
    return compare(native, reference, set(), set()) | dict(heaps=[case['lock_table_heap'] for case in cases],
        old_capacities=[case['old_lock_capacity'] for case in cases],
        new_capacities=[case['old_lock_capacity'] * 2 for case in cases])


def run_wake_world(args, binary, canonical, scratch):
    fixture_report = scratch / 'wake-fixtures.json'
    fixture_log = run([binary, '480', 'wake-world', fixture_report], scratch)
    if not fixture_report.is_file():
        raise ValueError(f'Wake fixture did not write its report\n{fixture_log[-1400:]}')
    fixtures = json.loads(fixture_report.read_text())
    if len(fixtures) != 480:
        raise ValueError(f'Wake fixture wrote {len(fixtures)} cases instead of 480')
    image = Xbe(args.xbe)
    code = _Code(image, '.text')
    if image.read(0x41e3c0, 4) != bytes.fromhex('10b63100') or image.read(0x41d95c, 8) != bytes.fromhex('604d2e00604d2e00'):
        raise ValueError('World fixture original callback tables changed')
    activation = set().union(*(complete_body(code, int(entry[0], 16)).code for entry in wake_binding.OWNERS.values()))
    body = set().union(*(complete_body(code, int(entry, 16)).code for entry in body_binding.OWNERS))
    parent, children = contact_impulse_sites(canonical, args.xbe)
    entries = {row['entry'] for row in fixtures}
    original = original_execution(fixtures, entries, activation | body | parent | children, scratch, args.xbe)
    covered = {pc for row in original['cases'] for pc in row['instructions']}
    # The deferred lookup rereads the queue. It can miss the just-matched
    # member only if a provider mutates the queue between the two searches.
    # Array growth cases deliberately stop at the original growth entry.
    exclusions = {0x31661c, 0x316d5f}
    outcome = compare(fixtures, original, activation - exclusions, entries)
    positive = [row for row in original['cases'] if 0x316d97 in row['instructions'] and 0x3239f7 in row['instructions']]
    by_entry = Counter(f'{row["entry"]:x}' for row in positive)
    if set(by_entry) != {'1d92c0', '20ecf7'} or not {0x2e3250, 0x31b610} <= {row['exit_entry'] for row in original['cases']}:
        raise ValueError('World wake missed composed activation or its live service boundaries')
    if args.linked_fixture:
        outcome['linked_wake_growth'] = run_linked_wake_growth(args, binary, scratch, image, code, fixtures,
                                                             activation | body | parent | children)
        outcome['linked_listener_motion'] = run_linked_listener_motion(args, binary, scratch, image, code)
        outcome['linked_nonprimary_heap_destruction'] = run_linked_nonprimary_heap_destruction(args, binary, scratch, image, code)
        outcome['linked_fixed_policies_and_shapes'] = run_linked_fixed_policies_and_shapes(args, binary, scratch, image, code)
    return outcome | dict(activation_sites=len(activation), compared_activation_sites=len(activation & covered),
                          uncovered_activation_sites=[f'{pc:x}' for pc in sorted(activation - covered)],
                          active_island_and_velocity_writes=dict(by_entry), linked_phantom_world=bool(args.linked_fixture),
                          supplied_callee_results=False)


def verify(args, scratch):
    sources = [ROOT / SOURCE, HEADER, VELOCITY_SOURCE, VELOCITY_HEADER, IMPULSE_HEADER, FIXTURE, BODY_HEADER, PHANTOM_FORCE,
               WORLD_SOURCE, WAKE_HEADER, Path(wake_binding.__file__),
               Path(__file__).resolve(), Path(binding.__file__), Path(velocity_binding.__file__), Path(impulse_binding.__file__),
               Path(body_binding.__file__), Path(select_binding.__file__),
               ROOT / 'src/physics/runtime/native_tu15_phantom_island.hpp',
               ROOT / 'tools/generate_phantom_force_tu15_20261011.py',
               ROOT / 'src/physics/vehicles/native_tu15_vehicle_wheel_stage.hpp',
               ROOT / 'tools/oracle_sandbox_first_person_hardware_tu15.py',
               ROOT / 'tools/specialize_native_operands.py', *remaps.SOURCES]
    if (args.wake_world or args.world_lock_registry) and args.linked_fixture:
        sources.extend(ROOT / name for name in ('tools/native_havok_primary_pool_inputs_tu15.py',
            'tools/native_body_deletion_listener_inputs_tu15.py', 'src/physics/runtime/native_tu15_body_deletion_listener_frame.hpp',
            'tools/generate_phantom_world_tu15_20261011.py', 'src/physics/physics_phantom_world_tu15_generated.cpp',
            'src/physics/runtime/native_tu15_array_growth_frame.hpp', 'src/physics/runtime/native_tu15_array_allocator_abi.hpp',
            'src/physics/runtime/native_tu15_pool_allocator_abi.hpp', 'src/physics/runtime/native_tu15_main_heap_abi.hpp',
            'src/physics/runtime/native_tu15_sized_release_frame.hpp', 'src/physics/native_tu15_main_heap_release.cpp',
            'tools/native_body_motion_snapshot_replacements.py', 'src/physics/runtime/native_tu15_world_leaves.hpp',
            'src/physics/runtime/native_tu15_component_body_position_frame.hpp',
            'src/physics/runtime/native_tu15_matrix_leaves.hpp', 'src/physics/runtime/native_tu15_object_tick.hpp',
            'src/rendering/renderer/native_tu15_body_matrix.hpp', 'src/rendering/renderer/native_tu15_body_matrix_systems.hpp',
            'tools/validate_native_body_destruction_frame_tu15.py', 'tools/native_havok_base_lock_inputs_tu15.py',
            'src/physics/runtime/native_tu15_body_destruction_frame.hpp',
            'src/physics/runtime/native_tu15_allocator_owner_dispatch.hpp',
            'src/physics/runtime/native_tu15_raw_allocator_abi.hpp',
            'src/physics/runtime/native_tu15_main_heap_allocate_abi.hpp',
            'src/physics/native_tu15_raw_allocator.cpp', 'src/physics/native_tu15_main_heap_allocate.cpp',
            'include/halo2/native_tu15_base_lock.hpp', 'src/physics/native_tu15_base_lock.cpp'))
    def hashes():
        return {str(path.relative_to(ROOT)): sha256(path.read_bytes()).hexdigest() for path in sources}
    initial_hashes = hashes()
    force = PHANTOM_FORCE.read_text()
    if body_binding.install(force) != force:
        raise ValueError('Phantom force did not bind all native body-velocity owners')
    canonical = (ROOT / SOURCE).read_text()
    alias, proof = specialize(canonical)
    # The later 20F900 stage adds a local before the 20E350 bridge, outside
    # its own instruction range. Verify both stages, including that insertion.
    declaration = '    std::uint32_t contact_select_entry;\n'
    start, _ = binding.body_span(alias)
    if (proof.get('native_spatial_owners', []).count('20f900') != 1 or
            select_binding.install(canonical, alias) != (alias, ['20f900']) or
            alias.count(declaration) != 1 or not alias.startswith(declaration, start)):
        raise ValueError('Vehicle contact selection or setup declaration changed')
    setup = alias[:start] + alias[start + len(declaration):]
    if proof.get('native_spatial_owners', []).count('20e350') != 1 or binding.install(canonical, setup) != (setup, ['20e350']):
        raise ValueError('Vehicle setup did not bind exactly once in the production unit')
    if (proof.get('native_spatial_owners', []).count('20ecf7') != 1 or
            impulse_binding.install(canonical, alias) != (alias, ['20ecf7'])):
        raise ValueError('Vehicle contact impulse did not bind exactly once in the production unit')
    velocity = VELOCITY_SOURCE.read_text()
    velocity_alias, velocity_proof = specialize(velocity)
    velocity_entries = [pc for _, pc, _, _ in velocity_binding.OWNERS]
    if (any(velocity_proof.get('native_spatial_owners', []).count(pc) != 1 for pc in velocity_entries)
            or velocity_binding.install(velocity, velocity_alias) != (velocity_alias, velocity_entries)):
        raise ValueError('Vehicle velocity functions did not bind once in the production unit')
    declarations = []
    for entry, _, _, operation in velocity_binding.OWNERS:
        body = velocity_binding.declaration(entry) + velocity_binding.native_branch(operation)
        if velocity_alias.count(body) != 1:
            raise ValueError(f'Vehicle velocity {entry} build branch differs')
        declarations.append(body + '\n    throw std::logic_error("Vehicle velocity escaped the TU1.5 branch");\n}\n')
    (scratch / 'vehicle_velocity_bound_entry.inc').write_text('\n'.join(declarations))
    remaps.write(scratch, 'vehicle_sites')
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
             *(f'-I{path}' for path in (ROOT / 'include', ROOT / 'src', ROOT / 'tests', scratch))]
    if args.full_syntax:
        for name, source in [('vehicle-motion', alias), ('vehicle-update', velocity_alias), ('phantom-force', force)]:
            production = scratch / f'{name}.cpp'
            production.write_text(source)
            run([args.compiler, *flags, '-fsyntax-only', production], scratch)
    if args.wake_world or args.world_lock_registry:
        world = WORLD_SOURCE.read_text()
        world_alias, world_proof = specialize(world)
        bound = [entry[0] for entry in wake_binding.OWNERS.values()]
        if (wake_binding.install(world, world_alias) != (world_alias, bound) or
                any(world_proof['native_spatial_owners'].count(entry) != 1 for entry in bound)):
            raise ValueError('Wake world native production binding differs')
        if args.linked_fixture and set(world_proof['native_main_heap_entries']) != {'232d20', '232c80'}:
            raise ValueError('World main-heap release or ledger owner is missing its native production binding')
        if args.full_syntax:
            production = scratch / 'world.cpp'
            production.write_text(world_alias)
            run([args.compiler, *flags, '-fsyntax-only', production], scratch)
    binary = args.linked_fixture
    if binary is None:
        binary = scratch / 'setup-tests'
        run([args.compiler, *flags, FIXTURE, '-o', binary], scratch)
    if args.contact_impulse:
        outcome = run_contact_impulse(args, binary, canonical, scratch)
    elif args.body_velocity:
        outcome = run_body_velocity(args, binary, canonical, scratch)
    elif args.wake_world:
        outcome = run_wake_world(args, binary, canonical, scratch)
    elif args.world_lock_registry:
        image = Xbe(args.xbe)
        outcome = run_linked_lock_names(args, binary, scratch, image, _Code(image, '.text'))
    else:
        routes = ('cursor', 'remap')
        count = 96
        fixtures = json.loads(run([binary, str(count), routes[0]], scratch))
        if json.loads(run([binary, str(count), routes[1]], scratch)) != fixtures:
            raise ValueError('Composed vehicle remap differs from the direct native route')
        parent, child = original_sites(canonical, args.xbe)
        original = original_execution(fixtures, (0x20e350, VELOCITY), parent | child, scratch, args.xbe)
        outcome = compare(fixtures, original, parent | child, {VELOCITY})
        outcome.update(parent_sites=len(parent), velocity_sites=len(child), direct_velocity_cases=count, routes=list(routes))
    if hashes() != initial_hashes:
        raise ValueError('Vehicle setup proof inputs changed during validation')
    outcome.update(compiler=args.compiler, source_sha256=initial_hashes, velocity_bindings=velocity_entries,
                   linked_production_velocity_dispatch=bool(args.linked_fixture),
                   production_syntax_checked=args.full_syntax, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(outcome, indent=2) + '\n')
    family = ('World lock registry' if args.world_lock_registry else
              'contact impulse' if args.contact_impulse else 'body velocity' if args.body_velocity else
              'body wake and island activation' if args.wake_world else 'setup and inherited velocity')
    print(f'PASS: {outcome["cases"]} original vehicle {family} cases across all native observation routes')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--xbe', type=Path, default=NEW_DEFAULT)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--full-syntax', action='store_true')
    parser.add_argument('--linked-fixture', type=Path)
    stages = parser.add_mutually_exclusive_group()
    stages.add_argument('--contact-impulse', action='store_true')
    stages.add_argument('--body-velocity', action='store_true')
    stages.add_argument('--wake-world', action='store_true')
    stages.add_argument('--world-lock-registry', action='store_true')
    args = parser.parse_args()
    if args.world_lock_registry and args.linked_fixture is None:
        parser.error('--world-lock-registry requires --linked-fixture')
    with TemporaryDirectory(prefix='vehicle-physical-', dir=os.environ['HALO2_TEST_SCRATCH']) as scratch:
        verify(args, Path(scratch))


if __name__ == '__main__':
    main()
