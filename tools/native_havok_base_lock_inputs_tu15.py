"""Original Havok lock-registry inputs and boot-owned named allocations."""

from collections import Counter
import struct

import native_havok_primary_pool_inputs_tu15 as pool_inputs


LOCK = 0x2e12a0
REGISTRY_UPDATE = 0x2e11e0
FIND = 0x2e33f0
HAS_INDEX = 0x2e3350
READ_VALUE = 0x2e32e0
WRITE_VALUE = 0x2e3300
REMOVE = 0x2e3430
INSERT = 0x2e3370
COPY_NAME = 0x2e2e90
GROW = 0x2e3550
FILL = 0x2e2e60
RAW_ALLOCATE = 0x149bf0
RAW_FREE = 0x149c40
TAGGED_ALLOCATE = 0x233160
TAGGED_FREE = 0x2331a0
POOL_FREE = 0x233420
BASE_DESTRUCTOR = 0xb4150
ENTRY_POINTS = (LOCK, REGISTRY_UPDATE, REMOVE, INSERT, WRITE_VALUE)
CALL_GRAPH = (FIND, HAS_INDEX, READ_VALUE, COPY_NAME, RAW_FREE, TAGGED_FREE, POOL_FREE, GROW, FILL)
ALLOCATION_OWNERS = (RAW_ALLOCATE, TAGGED_ALLOCATE, pool_inputs.POOL_ALLOCATE)
GROWTH_ALLOCATION_OWNERS = (*ALLOCATION_OWNERS, pool_inputs.ALLOCATE, pool_inputs.POOL_ALLOCATE)
REGISTRY_OBJECT, TABLE, OBJECTS, STRINGS = 0x600d0000, 0x600d1000, 0x600d2000, 0x600d3000


def hash_slot(key, mask):
    return ((key >> 4) * 0x9e3779b1) & mask


def declare_registry(index, retained, registered, payload, cluster, *, object_address=None):
    mask = (7, 15, 31, 63)[index % 4]
    wanted_home = (index % 7 if index % 2 else mask - 1) & mask
    body = object_address if object_address is not None else next(
        OBJECTS + 16 * step for step in range(mask + 1) if hash_slot(OBJECTS + 16 * step, mask) == wanted_home)
    keys = [0] * (mask + 1)
    values = [0] * (mask + 1)
    width = (mask + 1) * 0x10
    seen = []
    # Two colliding keys before or after the target, plus one nearby home
    # address. The placement order is part of the declared fixture.
    candidates = [body + width, body + width * 2, body + 0x10]
    candidates.extend(body + width * step for step in range(3, cluster))
    if registered:
        candidates.insert(cluster % 3, body)
    for sequence, key in enumerate(candidates[:cluster + (1 if registered else 0)]):
        slot = hash_slot(key, mask)
        while keys[slot]:
            slot = (slot + 1) & mask
        keys[slot] = key
        values[slot] = payload if key == body else STRINGS + 0x20 * sequence
        seen.append(key)
    if registered and body not in seen:
        raise ValueError('Declared registered key did not enter the table')

    memory = retained | {REGISTRY_OBJECT: bytearray(4096), TABLE: bytearray(4096), OBJECTS: bytearray(4096), STRINGS: bytearray(4096)}
    if 0x48c000 in memory:
        page = bytearray(memory[0x48c000])
        struct.pack_into('<I', page, 0x93c, REGISTRY_OBJECT)
        memory[0x48c000] = page
    else:
        memory[0x48c93c] = struct.pack('<I', REGISTRY_OBJECT)
    struct.pack_into('<III', memory[REGISTRY_OBJECT], 8, TABLE, len(seen), mask)
    struct.pack_into('<' + 'I' * len(keys), memory[TABLE], 0, *keys)
    struct.pack_into('<' + 'I' * len(values), memory[TABLE], (mask + 1) * 4, *values)
    if object_address is None:
        struct.pack_into('<IHH', memory[OBJECTS], body - OBJECTS, 0x41e3c0, 0x80a0, 1)
    for i in range(4):
        value = f'retained registry member {i}'.encode('ascii')
        memory[STRINGS][i * 0x20:i * 0x20 + len(value)] = value
    value = b'new original registry name'
    memory[STRINGS][0xc0:0xc0 + len(value)] = value
    return memory, body, keys.index(body) if registered else None


def fixtures(args, scratch, image, code, initialized, first_id):
    allocation_sizes = (1, 5, 17, 31, 80, 128, 510, 768)
    requests = [pool_inputs.fixture(i, RAW_ALLOCATE, initialized, (size, 0x11), pool_inputs.ALLOCATOR)
                for i, size in enumerate(allocation_sizes)]
    preparation = pool_inputs.hardware(scratch / 'lock-names', args.xbe, code, requests,
                                      (RAW_ALLOCATE, TAGGED_ALLOCATE, pool_inputs.POOL_ALLOCATE), (RAW_ALLOCATE,))
    prepared = []
    for i, row in enumerate(preparation):
        banks = pool_inputs.retained(row)
        pointer = row['exit']['gp'][0]
        if (pool_inputs.read_word(pointer - 16, banks) != 0x02345656 or
                pool_inputs.read_word(pointer - 12, banks) != allocation_sizes[i] or
                pool_inputs.read_word(pointer - 8, banks) != 0x11):
            raise ValueError('Original allocator did not return the actual tagged name')
        name = b'N' * (allocation_sizes[i] - 1) + b'\0'
        start = pointer - pool_inputs.HEAP
        banks[pool_inputs.HEAP][start:start + len(name)] = name
        prepared.append((banks, pointer))

    result = []
    for index, (banks, pointer) in enumerate(prepared):
        for variant in range(2):
            retained, obj, _ = declare_registry(index, banks, True, pointer, (index % 3) + 1)
            entry = (LOCK if index % 2 else BASE_DESTRUCTOR) if variant == 0 else LOCK
            arguments = () if entry == BASE_DESTRUCTOR else ((0,) if variant == 0 else (STRINGS + 0xc0,))
            row = pool_inputs.fixture(first_id + len(result), entry, retained, arguments, obj)
            if variant:
                row['exit_entry'] = RAW_ALLOCATE
            result.append(row)
    for i in range(24):
        variant = i % 6
        registered = variant in (2, 3)
        tables = {0x48c938: struct.pack('<I', pool_inputs.ALLOCATOR),
                  pool_inputs.ALLOCATOR: image.read(pool_inputs.ALLOCATOR, 4),
                  0x45f4cc: image.read(0x45f4cc, 8)}
        base, obj, slot = declare_registry(i, tables, registered, 0, (i % 3) + 1)
        if variant == 0:
            entry, arguments, receiver = LOCK, (0,), obj
        elif variant == 1:
            entry, arguments, receiver = REGISTRY_UPDATE, (obj, 0), REGISTRY_OBJECT
        elif variant == 2:
            entry, arguments, receiver = WRITE_VALUE, (slot, STRINGS + 0xc0), REGISTRY_OBJECT + 8
        elif variant == 3:
            entry, arguments, receiver = REMOVE, (slot,), REGISTRY_OBJECT + 8
        elif variant == 4:
            entry, arguments, receiver = INSERT, (obj, STRINGS + 0xc0), REGISTRY_OBJECT + 8
        else:
            entry, arguments, receiver = LOCK, (STRINGS + 0xc0,), obj
        row = pool_inputs.fixture(first_id + len(result), entry, base, arguments, receiver)
        if variant == 5:
            row['exit_entry'] = RAW_ALLOCATE
        result.append(row)
    for index, (banks, pointer) in enumerate(prepared):
        for existing in (False, True):
            retained, obj, _ = declare_registry(index, banks if existing else initialized,
                                                existing, pointer, index % 3 + 1)
            name = bytes(65 + i % 26 for i in range(allocation_sizes[index] - 1)) + b'\0'
            start = 0xc0 + index % 4
            retained[STRINGS][start:start + len(name)] = name
            row = pool_inputs.fixture(first_id + len(result), LOCK, retained, (STRINGS + start,), obj)
            row['compose_allocation'] = True
            result.append(row)

    capacities = (8, 16, 32, 64, 8, 16)
    requests = [pool_inputs.fixture(i, pool_inputs.ALLOCATE, initialized, (capacity * 8, 0x12), pool_inputs.ALLOCATOR)
                for i, capacity in enumerate(capacities)]
    tables = pool_inputs.hardware(scratch / 'lock-tables', args.xbe, code, requests,
                                  (pool_inputs.ALLOCATE, pool_inputs.POOL_ALLOCATE), (pool_inputs.ALLOCATE,))
    for i, original in enumerate(tables):
        capacity = capacities[i]
        existing = original['exit']['gp'][0]
        retained, obj, _ = declare_registry(i, pool_inputs.retained(original), False, 0, capacity // 2)
        table = retained.pop(TABLE)[:capacity * 8]
        offset = existing - pool_inputs.HEAP
        if offset < 0 or offset + len(table) > len(retained[pool_inputs.HEAP]):
            raise ValueError('Original allocator did not furnish the old native lock table')
        retained[pool_inputs.HEAP][offset:offset + len(table)] = table
        struct.pack_into('<I', retained[REGISTRY_OBJECT], 8, existing)
        row = pool_inputs.fixture(first_id + len(result), LOCK, retained, (STRINGS + 0xc0,), obj)
        row['compose_allocation'] = True
        row['grow_registry'] = True
        result.append(row)
    return result


def summarize(rows):
    frees = sum(store['instruction'] == 0x233470 for row in rows for store in row['writes'])
    removed = sum(store['instruction'] == 0x2e3441 for row in rows for store in row['writes'])
    moves = sum(store['instruction'] == 0x2e34b2 for row in rows for store in row['writes'])
    if frees != 16 or removed <= 8 or moves == 0:
        raise ValueError('Base-lock cohort lost genuine frees or compacted table entries')
    return dict(cases=len(rows), real_tagged_frees=frees, removed_keys=removed, moved_keys=moves,
                continuations=dict(Counter(f'{row["exit_entry"]:x}' for row in rows)),
                ordered_stores=sum(len(row['writes']) for row in rows))


def summarize_allocation(native, original):
    if not original or any(row['allocation_owners'] != list(ALLOCATION_OWNERS) for row in native):
        raise ValueError('Named lock fixture missed the three native allocation owners')
    freemap = sum(0x23329a in row['instructions'] for row in original)
    newmap = sum(0x23331b in row['instructions'] or 0x2333b0 in row['instructions'] for row in original)
    names = sum(store['instruction'] == 0x23317f for row in original for store in row['writes'])
    frees = sum(store['instruction'] == 0x233470 for row in original for store in row['writes'])
    if names != len(original) or frees != len(original) // 2 or not freemap or not newmap:
        raise ValueError('Original named locks missed allocation publication, reuse, or replacement release')
    return dict(cases=len(original), published_names=names, replacement_frees=frees,
                freelist_allocations=freemap, fresh_allocations=newmap,
                ordered_stores=sum(len(row['writes']) for row in original),
                original_observed_instructions=sum(len(row['instructions']) for row in original),
                native_allocator_owners=[f'{entry:x}' for entry in ALLOCATION_OWNERS],
                matched_return_abi_and_retained_banks=True)


def summarize_growth(native, original):
    if not original or any(row['allocation_owners'] != list(GROWTH_ALLOCATION_OWNERS) for row in native):
        raise ValueError('Lock growth fixture missed the native name and table allocators')
    stores = [store for row in original for store in row['writes']]
    pointer_publications = sum(store['instruction'] == 0x2e3580 for store in stores)
    reclaimed_tables = sum(store['instruction'] == 0x233470 for store in stores)
    published_values = sum(store['instruction'] == 0x2e33e3 for store in stores)
    if pointer_publications != len(original) or reclaimed_tables != len(original) or not published_values:
        raise ValueError('Original lock growth lost rehash or old table reclamation')
    return dict(cases=len(original), pointer_publications=pointer_publications, reclaimed_tables=reclaimed_tables,
                published_values=published_values, ordered_stores=len(stores),
                original_observed_instructions=sum(len(row['instructions']) for row in original),
                native_allocator_owners=[f'{entry:x}' for entry in GROWTH_ALLOCATION_OWNERS],
                matched_return_abi_and_retained_banks=True)
