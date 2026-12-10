"""Prepare genuine TU1.5 Havok heap state for native allocation comparisons."""

from hashlib import sha256
import struct

from generate_physics_live_support_tu15 import complete_body
from validate_native_vehicle_motion_prologue_tu15 import original_execution


HEAP = 0x10061000
STACK = 0x60000800
CALLER = 0x100f000
ALLOCATOR = 0x486080
ALLOCATE = 0x149da0
POOL_ALLOCATE = 0x233250


def fixture(index, entry, retained, arguments=(), receiver=0):
    stack = bytearray(4096)
    struct.pack_into('<' + 'I' * (1 + len(arguments)), stack, STACK & 0xfff, CALLER, *arguments)
    retained = retained | {STACK & ~0xfff: stack}
    abi = dict(gp=[0, receiver, 0, 0, STACK, 0, 0, 0], eflags=0x202, mxcsr=0x1f80,
               x87_control_word=0x27f, x87_status=0, x87_tag=0xffff, x87_values=[], xmm_words=[[0] * 4 for _ in range(8)], fs_base=0)
    banks = [dict(address=address, hex=raw.hex()) for address, raw in sorted(retained.items())]
    return dict(id=index, entry=entry, exit_entry=CALLER, return_address=CALLER, entry_abi=abi, initial_banks=banks)


def hardware(directory, xbe, code, rows, owners, entries=None):
    directory.mkdir()
    sites = set().union(*(complete_body(code, pc).code for pc in owners))
    return original_execution(rows, entries if entries is not None else owners, sites, directory, xbe)['cases']


def retained(row):
    return {bank['address']: bytearray.fromhex(bank['hex']) for bank in row['final_banks']}


def read_word(address, banks):
    return next(struct.unpack_from('<I', raw, address - start)[0]
                for start, raw in banks.items() if start <= address and address + 4 <= start + len(raw))


def initialize(directory, xbe, image, code):
    boot_entry = 0x149520
    globals_page = 0x486000
    globals_image = bytearray(image.read(globals_page, 4096))
    struct.pack_into('<I', globals_image, 0x5c, HEAP)
    initial = {globals_page: globals_image, HEAP: bytes(0x106000)}
    rows = [fixture(0, boot_entry, initial)]
    boot, = hardware(directory, xbe, code, rows, (boot_entry, 0x232de0, 0x2e1040), (boot_entry,))
    initialized = retained(boot)
    mode, fixed, pool = struct.unpack_from('<III', initialized[globals_page], 0x64)
    if (mode, fixed, pool) != (1, HEAP, HEAP + 0x15040) or read_word(pool, initialized) != 0x4638b8:
        raise ValueError('TU1.5 boot did not initialize the fixed and primary allocators')
    initialized.pop(STACK & ~0xfff)
    # Select the primary pool as at 1CB2D1, retaining the boot-created tables.
    mode_store = code.at(0x1cb2d1)
    if mode_store.mnemonic != 'mov' or mode_store.op_str != 'dword ptr [0x486064], 2':
        raise ValueError('TU1.5 primary-pool selector changed')
    struct.pack_into('<I', initialized[globals_page], 0x64, 2)
    live_allocator = bytearray(image.read(0x48c000, 4096))
    struct.pack_into('<I', live_allocator, 0x938, ALLOCATOR)
    initialized[0x48c000] = live_allocator
    for address in (0x45f000, 0x463000):
        initialized[address] = image.read(address, 4096)

    return initialized, dict(bootstrap_entry=f'{boot_entry:x}', initial_pool_address=f'{pool:x}',
                             bootstrap_original_ordered_stores=len(boot['writes']),
                             initial_heap_sha256=sha256(initialized[HEAP]).hexdigest())
