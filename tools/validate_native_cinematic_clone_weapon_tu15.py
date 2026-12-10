#!/usr/bin/env python3
"""Physically compare unchanged Xbox and MCC cinematic weapon selection through the factory call."""

import argparse
import ctypes as C
import hashlib
import json
import os
import signal
import struct
from pathlib import Path

from capstone import Cs, CS_ARCH_X86, CS_MODE_64
from capstone.x86_const import X86_OP_MEM, X86_REG_RIP

from audit_workshop_compatibility import CATALOG, MCC_PIN, Pe64, xbox_catalog
from mcc_content import MccCache
from validate_native_campaign_ai_save_actor_tu15 import NEW_DEFAULT, NEW_PIN, ROOT, Xbe, digest, run

XBOX_ENTRY, XBOX_PLACEMENT, XBOX_BIRTH = 0x13ed30, 0xb9960, 0xb9b70
MCC_ENTRY, MCC_BIRTH = 0x1806f45b0, 0x1808d8880
BASE, STACK, STOP, BRIDGE = 0x1000000, 0x2000000, 0x3000000, 0x70000000
THREAD_STACK = STACK + 0xf000
NONE = 0xffffffff
LOCAL, PLAYER_POOL, PLAYER_ROWS, BITMAP, OBJECT_POOL, HEADERS, OBJECTS, TAGS, DEFINITIONS, SCENARIO, PROFILE, DEFAULTS = (
    BASE + offset for offset in (0, 0x100, 0x1000, 0x200, 0x6000, 0x6100, 0x6800, 0xd000, 0x10000, 0x14000, 0x15000, 0x15100))
XBOX_BINDINGS = {0x4f54f0: LOCAL, 0x4f54f4: PLAYER_POOL, 0x4ecbd0: OBJECT_POOL, 0x4f0414: TAGS, 0x4ecc20: SCENARIO}
PARENT = 0xdf350004
PARENT_MARKER, CHILD_MARKER = 0x0a0007ad, 0
CLASS = {'melee': 0, 'sword': 1, 'rifle': 2, 'pistol': 3, 'missile': 4, 'support': 5, 'other': 6, 'other2': 7}
CLASSES = (
    (0x0500000a, 0x05000722, 0x05000720, 0x06000721, 0x0700071e, 0x0700071f, 0x0400054b, 0x07000001),
    (0x0500000a, 0x05000731, 0x0500072f, 0x06000730, 0x0700072d, 0x0700072e, 0x04000557, 0x07000001),
)
STEAM = Path.home() / '.local/share/Steam/steamapps/common/Halo The Master Chief Collection/halo2'
PREPARED = ROOT / 'assets/imported/mcc-7fde0eefc11d4530beed3cb109781361/halo2'
SOURCE_MAP_PIN = '3a0e239e4aa9fbceec4af05098e737f206abc58b6cef5151fd4f49adec12b2ac'
PREPARED_MAP_PIN = '96fda820e61091c1dca5a0d85b234becfb7b618b25977f33ce683f0f15ad5495'


def authored_map(directory, pin):
    path = directory / 'h2_maps_win64_dx11/07b_forerunnership.map'
    assert digest(path) == pin
    cache = MccCache(path)
    try:
        scenario = cache.tags[cache.u32(cache.index + 12)]['offset']
        nodes = list(cache.block(scenario + 0x238, 20))
        strings = cache.pointer(cache.u32(scenario + 0x1b4), cache.magic, cache.u32(scenario + 0x1b0))
        calls = []
        for index, address in enumerate(nodes):
            salt, opcode, result, flags, _, _, datum = struct.unpack_from('<4H3I', cache.data, address)
            if opcode != 854 or flags & 7:
                continue
            inputs = []
            for _ in range(4):
                name_salt, _, kind, _, next_datum, text, raw = struct.unpack_from('<4H3I', cache.data, nodes[datum & 0xffff])
                assert name_salt == datum >> 16
                inputs.append(dict(datum=hex(datum), type=kind, text=cache.string(strings + text, 128), value=hex(raw)))
                datum = next_datum
            assert datum == NONE
            calls.append(dict(node=index, salt=hex(salt), opcode=opcode, type=result, inputs=inputs))
        assert len(calls) == 1 and [row['text'] for row in calls[0]['inputs']] == [
            'cinematic_clone_players_weapon', 'chief', 'right_hand', '']
        assert [row['value'] for row in calls[0]['inputs'][1:]] == ['0xffff007e', hex(PARENT_MARKER), '0x0']
        profile = next(iter(cache.block(scenario + 0xf8, 0x44)))
        fallback = []
        for offset in (0x2c, 0x38):
            datum = cache.u32(profile + offset)
            tag = cache.tags[datum]
            assert tag['group'] == 'weap'
            fallback.append(dict(definition=hex(datum), path=tag['name'],
                class_id=hex(cache.u32(tag['offset'] + 0x288))))
        assert [tag['class_id'] for tag in fallback] == ['0x500072f', '0x6000730']
        return dict(path=str(path), sha256=pin, calls=calls, first_starting_profile=fallback)
    finally:
        cache.close()


def source_owners(xbox, pe):
    from generate_physics_live_support_tu15 import complete_body
    from oracle_smg_firing_1_1 import _Code

    xcode = _Code(xbox, '.text')
    xsites = set().union(*(complete_body(xcode, entry).code for entry in (XBOX_ENTRY, 0xce340, XBOX_PLACEMENT, 0xbcdf0)))
    cs = Cs(CS_ARCH_X86, CS_MODE_64)
    cs.detail = True
    spans = ((MCC_ENTRY, 0x1806f49c9), (0x1806a7c60, 0x1806a7c70), (0x1806aa720, 0x1806aa76f),
             (0x1800455c0, 0x1800455c4), (0x18067b040, 0x18067b0f0), (0x1808d7000, 0x1808d700f),
             (0x18076b320, 0x18076b337), (0x1808fa820, 0x1808fa877), (0x1808f93f0, 0x1808f9467))
    msites = {instruction.address: instruction for start, end in spans for instruction in cs.disasm(pe.read(start, end - start), start)}

    def global_at(address):
        instruction = msites[address]
        address_operand = next(operand for operand in instruction.operands
            if operand.type == X86_OP_MEM and operand.mem.base == X86_REG_RIP)
        return address + instruction.size + address_operand.mem.disp

    bindings = {global_at(site): value for site, value in ((0x1806a7c60, PLAYER_POOL), (0x1806f4632, OBJECT_POOL),
        (0x1808d7003, BASE), (0x1806f474e, SCENARIO), (0x1806f4782, BASE), (0x1806f4776, BASE),
        (0x1806f481a, TAGS), (0x1806f4821, BASE))}
    assert len(bindings) == 8
    return xsites, msites.keys(), bindings, dict(
        xbox_sha256=hashlib.sha256(b''.join(xcode.at(pc).bytes for pc in sorted(xsites))).hexdigest(),
        mcc_sha256=hashlib.sha256(b''.join(msites[pc].bytes for pc in sorted(msites))).hexdigest())


def placement_constants(xbox):
    constants = {0x46a0d0: xbox.read(0x46a0d0, 4)}
    for address in (0x474d08, 0x474d10):
        encoded = constants[address] = xbox.read(address, 4)
        vector = struct.unpack('<I', encoded)[0]
        constants[vector] = xbox.read(vector, 12)
    return constants


def executable(scratch, name, text_address, text_bytes, bitness, globals_):
    (scratch / f'{name}.text').write_bytes(text_bytes)
    ranges = {address & ~4095: 0x1000 for address in globals_}
    ranges.update({BASE: 0x18000, STACK: 0x10000})
    assembly = f'.code{bitness}\n.section .source_text,"ax"\n.incbin "{scratch / (name + ".text")}"\n'
    script = f'ENTRY(_start)\nSECTIONS {{ .source_text 0x{text_address:x}:{{*(.source_text)}} '
    for number, (address, size) in enumerate(sorted(ranges.items())):
        section = f'.fixture_{number}'
        assembly += f'.section {section},"aw"\n.space {size}\n'
        script += f'{section} 0x{address:x}:{{*({section})}} '
    assembly += '.section .bridge,"ax"\n.globl _start\n_start:\nint3\n'
    script += f'.bridge 0x{BRIDGE:x}:{{*(.bridge)}} }}\n'
    source, layout = scratch / f'{name}.s', scratch / f'{name}.ld'
    source.write_text(assembly)
    layout.write_text(script)
    run(['as', f'--{bitness}', source, '-o', scratch / f'{name}.o'])
    binary = scratch / name
    run(['ld', '-m', 'elf_i386' if bitness == 32 else 'elf_x86_64', '-T', layout, scratch / f'{name}.o', '-o', binary])
    return binary


class Registers(C.Structure):
    _fields_ = [(field, C.c_ulonglong) for field in (
        'r15 r14 r13 r12 rbp rbx r11 r10 r9 r8 rax rcx rdx rsi rdi orig_rax rip cs eflags rsp ss '
        'fs_base gs_base ds es fs gs').split()]


class Buffer(C.Structure):
    _fields_ = [('buffer', C.c_void_p), ('length', C.c_size_t)]


LIBC = C.CDLL(None, use_errno=True)
LIBC.ptrace.argtypes = [C.c_ulong, C.c_ulong, C.c_void_p, C.c_void_p]
LIBC.ptrace.restype = C.c_long
for operation in (LIBC.process_vm_readv, LIBC.process_vm_writev):
    operation.argtypes = [C.c_int, C.POINTER(Buffer), C.c_ulong, C.POINTER(Buffer), C.c_ulong, C.c_ulong]
    operation.restype = C.c_ssize_t


def ptrace(operation, child, value=None):
    if LIBC.ptrace(operation, child, None, value) == -1:
        raise OSError(C.get_errno(), f'Failed physical ptrace operation {operation}')


def transfer(child, address, data):
    local = C.create_string_buffer(data if isinstance(data, int) else bytes(data))
    count = data if isinstance(data, int) else len(data)
    source = Buffer(C.addressof(local), count)
    target = Buffer(address, count)
    operation = LIBC.process_vm_readv if isinstance(data, int) else LIBC.process_vm_writev
    if operation(child, C.byref(source), 1, C.byref(target), 1, 0) != count:
        raise OSError(C.get_errno(), f'Failed physical memory transfer at {address:x}')
    return local.raw[:count]


def physical(binary, mcc, banks, parent, sites):
    child = os.fork()
    if child == 0:
        try:
            ptrace(0, 0)
            os.execv(binary, [binary])
        finally:
            os._exit(127)
    try:
        _, status = os.waitpid(child, 0)
        assert os.WIFSTOPPED(status)
        ptrace(0x4200, child, 0x100000)
        for address, data in banks.items():
            transfer(child, address, data)
        regs = Registers()
        ptrace(12, child, C.byref(regs))
        regs.rip = MCC_ENTRY if mcc else XBOX_ENTRY
        regs.rsp = THREAD_STACK + 8 if mcc else THREAD_STACK
        regs.eflags = 0x202
        if mcc:
            regs.rcx, regs.rdx, regs.r8 = parent, PARENT_MARKER, CHILD_MARKER
            transfer(child, regs.rsp, struct.pack('<Q', STOP))
        else:
            transfer(child, regs.rsp, struct.pack('<4I', STOP, parent, PARENT_MARKER, CHILD_MARKER))
        ptrace(13, child, C.byref(regs))
        definition, request = None, None
        for count in range(3000):
            pc = regs.rip
            if pc == STOP:
                assert regs.rsp == THREAD_STACK + 16
                assert request is None
                return None, count, None
            if mcc and pc == MCC_BIRTH:
                assert struct.unpack('<Q', transfer(child, regs.rsp, 8)) == (0x1806f497e,)
                assert (regs.r8, regs.r9) == (parent, 0)
                return regs.rdx, count, None
            if not mcc and pc == XBOX_PLACEMENT:
                return_pc, definition, original_parent, location = struct.unpack('<4I', transfer(child, regs.rsp, 16))
                assert (return_pc, original_parent, location) == (0x13f034, parent, 0)
                request = regs.rsi
            if not mcc and pc == XBOX_BIRTH:
                assert struct.unpack('<2I', transfer(child, regs.rsp, 8)) == (0x13f03c, request)
                return definition, count, transfer(child, request, 0xc4)
            assert pc in sites, f'Original escaped authenticated clone selection at {pc:x}'
            ptrace(9, child)
            _, status = os.waitpid(child, 0)
            assert os.WIFSTOPPED(status) and os.WSTOPSIG(status) == signal.SIGTRAP, f'Original fault at {pc:x}'
            ptrace(12, child, C.byref(regs))
        raise RuntimeError('Original selection did not reach the placement boundary')
    finally:
        try:
            os.kill(child, signal.SIGKILL)
        except ProcessLookupError:
            pass
        os.waitpid(child, 0)


def definition(name):
    return 0xbf310010 + CLASS[name] if name is not None else NONE


def cases():
    def unit(*weapons, primary=0, secondary=1, inhibited=False):
        return (weapons + (None,) * (4 - len(weapons)), primary, secondary, inhibited)

    def row(name, expected, units=(), slots=(), players=None, profile=(), fallback=(), parent=PARENT, kind=0):
        return dict(name=name, expected=expected if isinstance(expected, tuple) else (expected, expected), units=units,
            slots=slots, players=players if players is not None else tuple(enumerate(range(len(units)))),
            profile=profile, fallback=fallback, parent=parent, kind=kind)

    return (
        row('no_parent', None, parent=NONE),
        row('no_players_no_fallback', None),
        row('first_rifle_over_pistol', 'rifle', (unit('pistol', 'rifle'),), (0,)),
        row('immediate_rifle_ignores_lower_rank', 'rifle', (unit('rifle', 'pistol', 'support'),), (0,)),
        row('pistol_then_sword', 'pistol', (unit('sword', 'pistol', 'melee'),), (0,)),
        row('first_equal_rank', 'other2', (unit('other2', 'other'),), (0,)),
        row('spare_rifle', 'rifle', (unit('pistol', 'missile', 'rifle'),), (0,)),
        row('spare_with_no_current_slots', 'support', (unit(None, 'support', primary=-1, secondary=-1),), (0,)),
        row('only_first_spare', 'missile', (unit(None, None, 'missile', 'rifle'),), (0,)),
        row('first_unit_has_no_weapons_then_profile', 'sword', (unit(), unit('rifle')), (0, 1), profile=('sword',)),
        row('inhibited_unit_skipped', 'pistol', (unit('rifle', inhibited=True), unit('pistol')), (0, 1)),
        row('local_order_differs_from_occupied', ('pistol', 'rifle'), (unit('rifle'), unit('pistol')), (1, 0)),
        row('remote_second_bitmap_word', ('sword', 'rifle'), (unit('rifle'),), (), ((0, None), (33, 0)), profile=('sword',)),
        row('player_with_no_unit_skipped', 'melee', (unit('melee'),), (0, 1), ((0, None), (1, 0))),
        row('first_profile_second_weapon', 'support', profile=(None, 'support')),
        row('first_profile_beats_biped_fallback', 'other', profile=('other',), fallback=('rifle',)),
        row('biped_authored_list', 'pistol', fallback=(None, 'support', 'pistol', 'sword')),
        row('nonbiped_ignores_authored_list', None, kind=1, fallback=('rifle',)),
        row('melee_beats_missile', 'melee', (unit('missile', 'melee'),), (0,)),
    )


def banks(case, mcc_classes, mcc_layout, mcc_bindings):
    data = bytearray(0x18000)

    def put(address, value, width=4):
        data[address - BASE:address - BASE + width] = int(value & ((1 << (width * 8)) - 1)).to_bytes(width, 'little')

    def object_(slot, kind, tag):
        offset = OBJECTS + slot * 0x300
        put(HEADERS + slot * 12 + 3, kind, 1)
        put(HEADERS + slot * 12 + 8, offset - BASE - 0x50 if mcc_layout else offset)
        put(offset, tag)
        return offset

    for index in range(4):
        slot = case['slots'][index] if index < len(case['slots']) else None
        put(LOCAL + 0xc + index * 4, 0xa4100000 | slot if slot is not None else NONE)
    stride = 0x224 if mcc_layout else 0x21c
    put(PLAYER_POOL + 0x24, stride)
    put(PLAYER_POOL + (0x3c if mcc_layout else 0x38), max((slot for slot, _ in case['players']), default=-1) + 1)
    put(PLAYER_POOL + (0x48 if mcc_layout else 0x44), PLAYER_ROWS - PLAYER_POOL if mcc_layout else PLAYER_ROWS, 8 if mcc_layout else 4)
    put(PLAYER_POOL + (0x50 if mcc_layout else 0x48), BITMAP - PLAYER_POOL if mcc_layout else BITMAP, 8 if mcc_layout else 4)
    for slot, unit in case['players']:
        bitmap = BITMAP + (slot // 32) * 4
        flags = int.from_bytes(data[bitmap - BASE:bitmap - BASE + 4], 'little')
        put(bitmap, flags | 1 << (slot % 32))
        put(PLAYER_ROWS + slot * stride, 0xce40, 2)
        put(PLAYER_ROWS + slot * stride + 0x2c, 0xf1760000 | unit if unit is not None else NONE)
    put(OBJECT_POOL + (0x48 if mcc_layout else 0x44), HEADERS - OBJECT_POOL if mcc_layout else HEADERS, 8 if mcc_layout else 4)
    if not mcc_layout:
        put(OBJECT_POOL + 0x24, 12)
        put(OBJECT_POOL + 0x38, 24)
    for index, (weapons, primary, secondary, inhibit) in enumerate(case['units']):
        record = object_(index, 0, 0xade2000f)
        put(record + 0x10a, 4 if inhibit else 0, 1)
        put(record + (0x226 if mcc_layout else 0x212), primary, 1)
        put(record + (0x227 if mcc_layout else 0x213), secondary, 1)
        for slot, name in enumerate(weapons):
            weapon = 6 + index * 4 + slot
            put(record + (0x22c if mcc_layout else 0x218) + slot * 4, 0xdf980000 | weapon if name else NONE)
            if name:
                object_(weapon, 2, definition(name))
    parent = object_(4, case['kind'], 0xade2000f)
    put(HEADERS + 4 * 12, PARENT >> 16, 2)
    put(parent + 0xaa, case['kind'], 1)
    put(parent + 0x138, 0xff82, 2)
    put(parent + 0x13c, 0xca110022)
    for slot, class_id in enumerate(CLASSES[int(mcc_classes)]):
        record = DEFINITIONS + slot * 0x400
        put(TAGS + (slot + 0x10) * 16 + 8, record - BASE if mcc_layout else record)
        put(record + 0x288, class_id)
    biped = DEFINITIONS + 0x2800
    put(TAGS + 0xf * 16 + 8, biped - BASE if mcc_layout else biped)
    put(biped + 0x1c0, len(case['fallback']))
    put(biped + 0x1c4, DEFAULTS - BASE if mcc_layout else DEFAULTS)
    for index, name in enumerate(case['fallback']):
        put(DEFAULTS + index * 8 + 4, definition(name))
    put(SCENARIO + 0xf8, bool(case['profile']))
    put(SCENARIO + 0xfc, PROFILE - BASE if mcc_layout else PROFILE)
    for number, offset in enumerate((0x2c, 0x38)):
        put(PROFILE + offset, definition(case['profile'][number] if number < len(case['profile']) else None))
    return {BASE: data, **{address: struct.pack('<Q' if mcc_layout else '<I', value)
        for address, value in (mcc_bindings if mcc_layout else XBOX_BINDINGS).items()}}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    xbox, pe = Xbe(NEW_DEFAULT), Pe64(STEAM / 'halo2.dll')
    assert digest(NEW_DEFAULT) == NEW_PIN
    name = 'cinematic_clone_players_weapon'
    xbox_declaration, = xbox_catalog(xbox)[name]
    mcc_declaration = pe.builtin(854)
    assert xbox_declaration['xbox_opcode'] == 873 and xbox_declaration['xbox_evaluator'] == '0x2b5e60'
    assert mcc_declaration['name'] == name and mcc_declaration['mcc_evaluator'] == '0x18078b580'
    assert xbox_declaration['xbox_arguments'] == mcc_declaration['arguments'] == [50, 11, 11]
    assert xbox_declaration['xbox_return_type'] == mcc_declaration['return_type'] == 4
    authored = [authored_map(STEAM, SOURCE_MAP_PIN), authored_map(PREPARED, PREPARED_MAP_PIN)]
    assert authored[0]['calls'] == authored[1]['calls']
    xbox_sites, mcc_sites, mcc_bindings, owners = source_owners(xbox, pe)
    section = xbox.section('.text')
    constants = placement_constants(xbox)
    xbox_binary = executable(scratch, 'xbox', section.va, xbox.section_bytes(section), 32, {*XBOX_BINDINGS, *constants})
    mcc_section = next((address, size) for address, size, _ in pe.sections if address <= MCC_ENTRY < address + size)
    mcc_binary = executable(scratch, 'mcc', mcc_section[0], pe.read(*mcc_section), 64, mcc_bindings)
    comparisons, evidence = [], []
    for mcc, binary, sites in ((False, xbox_binary, xbox_sites), (True, mcc_binary, mcc_sites)):
        for case in cases():
            original = banks(case, mcc, mcc, mcc_bindings)
            if not mcc:
                original.update(constants)
            observed, count, request = physical(binary, mcc, original, case['parent'], sites)
            expected = case['expected'][int(mcc)]
            assert observed == (definition(expected) if expected is not None else None), (case['name'], mcc, observed, expected)
            canonical = banks(case, mcc, False, mcc_bindings)
            if request is not None:
                canonical.update(constants)
            comparisons.append(dict(name=case['name'], parent=case['parent'], parent_marker=PARENT_MARKER,
                child_marker=CHILD_MARKER, mcc=mcc, expected=observed, placement=request.hex() if request else None,
                banks=[dict(address=address, before=data.hex()) for address, data in canonical.items()]))
            evidence.append(dict(name=case['name'], mcc=mcc, definition=observed, original_instructions=count,
                placement_bytes=len(request) if request else 0))
    fixture = scratch / 'comparisons.json'
    fixture.write_text(json.dumps(comparisons))
    paths = [ROOT / path for path in (
        'src/campaign/scripting/native_campaign_cinematic_clone_weapon_tu15.cpp',
        'src/campaign/scripting/native_campaign_script_builtins_tu15.cpp',
        'src/campaign/native_campaign_transition_participants_tu15.cpp',
        'src/gameplay/objects/native_object_factory_core_tu15.cpp',
        'tests/native_campaign_cinematic_clone_weapon_tu15_tests.cpp',
    )]
    proof = [*paths, Path(__file__).resolve(), CATALOG,
        ROOT / 'include/halo2/native_campaign_cinematic_clone_weapon_tu15.hpp',
        ROOT / 'tools/audit_workshop_compatibility.py']
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    outputs = {}
    for profile, options in (('optimized', ['-O2']), ('sanitizers', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'])):
        binary = scratch / f'candidate-{profile}'
        run(['c++', '-std=c++20', *options, '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
            '-I', ROOT / 'include', '-I', ROOT / 'src', *paths, '-o', binary])
        outputs[profile] = run([binary, fixture])
        print(outputs[profile], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, xbox_image_sha256=NEW_PIN, mcc_image_sha256=MCC_PIN,
        xbox_declaration=xbox_declaration, mcc_declaration=mcc_declaration, authored_maps=authored,
        source_owner_sha256=owners, original_execution='unchanged physically executed i386 and x86-64',
        physical_cases=evidence, results=outputs, source_hashes=pins, full_factory_or_attachment=False,
        production_binding=False, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
