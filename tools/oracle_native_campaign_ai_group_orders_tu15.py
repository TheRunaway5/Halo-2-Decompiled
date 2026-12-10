#!/usr/bin/env python3
"""Record unchanged TU1.5 group orders through the real squad and HS call edges."""

import argparse
import hashlib
import json
import os
import struct
import subprocess
from pathlib import Path

from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn import UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE, UC_MEM_READ
from unicorn import x86_const as reg

from inspect_multiplayer import Cache
from oracle_smg_firing_1_1 import Xbe
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN


ROOT = Path(__file__).resolve().parents[1]
MAP = ROOT / 'assets/disc/maps/01b_spacestation.map'
MAP_PIN = '5f79832ce3ae8035e547c5c673008802a4971fbf60551755fcc0553482843ae0'
BANK, SIZE, STACK, STOP = 0x2000000, 0x10000, 0x203f000, 0x3000000
GROUPS, SQUADS, SCENARIO, ORDERS, SCRIPTS, CLOCK = (
    BANK + 0x1000, BANK + 0x3000, BANK + 0x5000,
    BANK + 0x6000, BANK + 0x8000, BANK + 0x100)
GLOBALS = (0x4ecc20, 0x52be80, 0x52be7c, 0x51df54, 0x50ef04)
REGIONS = ((BANK, SIZE), *((cell, 4) for cell in GLOBALS))


def declared_cases(cache):
    authored = cache.block(cache.scenario + 0x240, 0x7c)
    assert cache.text(authored[0]) == '1st_hum_halla' and cache.h(authored[0] + 0x4c) == -1
    groups = cache.block(cache.scenario + 0x158, 0x24)
    assert [cache.h(row + 0x20) for row in groups[:4]] == [-1, 0, 0, -1]
    squads = cache.block(cache.scenario + 0x160, 0x74)
    assert cache.text(squads[0]) == '1st_hum_johnson' and cache.h(squads[0] + 0x26) == 2

    def case(name, *, entry=0x27f9c0, reference=0x40000000, order=0, force=0,
             child=True, squad=False, protect_group=False, protect_squad=False,
             script=False, target=STOP, count=None, clock=335):
        writes = []

        def put(address, width, value):
            writes.append([address, width, value & ((1 << (8 * width)) - 1)])

        for address, value in ((0x4ecc20, SCENARIO), (0x52be80, BANK + 0x200),
                               (0x52be7c, BANK + 0x300), (0x51df54, CLOCK),
                               (0x50ef04, 0x12345678), (CLOCK + 8, clock),
                               (BANK + 0x244, GROUPS), (BANK + 0x344, SQUADS),
                               (SCENARIO + 0x240, len(authored) if count is None else count),
                               (SCENARIO + 0x244, ORDERS), (SCENARIO + 0x1bc, SCRIPTS),
                               (SCRIPTS + 2 * 0x28 + 0x24, 0x931e007b)):
            put(address, 4, value)
        for i in range(4):
            row = GROUPS + i * 0x38
            put(row + 4, 4, 1 if i == 0 else -1)
            put(row + 8, 4, 0 if squad and i == 2 else -1)
            put(row + 0xc, 4, 2 if i == 1 else -1)
            put(row + 0x14, 2, 1 if protect_group else -1)
            put(row + 0x16, 1, 1)
            put(row + 0x18, 4, 0x12345678)
            put(row + 0x1c, 2, 0x7799)
            put(row + 0x1e, 2, 0x86af)
            put(row + 0x23, 1, int(child or i != 2))
        put(SQUADS + 2, 1, 4)
        put(SQUADS + 0x2a, 2, 1 if protect_squad else -1)
        put(SQUADS + 0x74, 2, -1)
        put(ORDERS + 0x4c, 2, 2 if script else cache.h(authored[0] + 0x4c))
        put(ORDERS + 0x7c + 0x24, 1, cache.data[authored[1] + 0x24] | int(protect_group or protect_squad))
        return dict(name=name, entry=entry, reference=reference, order=order, force=force,
                    stop=target, writes=writes)

    return [
        case('cairo-hall-order'),
        case('cairo-omits-inactive-balcony', child=False),
        case('masked-group-tag-2', reference=0x95550000),
        case('masked-group-tag-3', reference=0xdfff0000),
        case('negative-order-before-scenario', order=-1),
        case('invalid-scenario-order', order=len(authored)),
        case('signed-negative-count', count=-1),
        case('direct-squad-order', reference=0x21230007, target=0x20b150),
        case('cairo-johnson-squad', squad=True, target=0x20b150),
        case('cairo-protected-squad', squad=True, protect_squad=True),
        case('unforced-group-protected', entry=0x20b3e0, reference=0, protect_group=True),
        case('forced-group-overrides-protection', entry=0x20b3e0, reference=0,
             force=0xa6, protect_group=True, clock=0xffffffff),
        case('clear-group-order', entry=0x20b3e0, reference=0, order=-1, clock=0),
        case('group-script-before-descendants', script=True, target=0x211690),
        case('squad-order-without-script', entry=0x29b450, reference=0x21230007),
        case('squad-order-script-expression', entry=0x29b450, reference=0x21230007,
             script=True, target=0x211690),
    ]


class Reference:
    def __init__(self, image, scratch):
        self.image = image
        self.scratch = scratch
        self.text = next(s for s in image.sections if s.name == '.text')
        (scratch / 'text.bin').write_bytes(image.section_bytes(self.text))
        self.observer = scratch / 'observer'
        subprocess.run(['c++', '-std=c++20', '-O2',
                        ROOT / 'tools/observe_native_campaign_ai_orders_tu15.cpp',
                        '-o', self.observer], check=True, capture_output=True)

    def initial(self, spec):
        guest = Uc(UC_ARCH_X86, UC_MODE_32)
        guest.mem_map(0x10000, 0x600000)
        for section in self.image.sections:
            guest.mem_write(section.va, self.image.section_bytes(section))
        guest.mem_map(BANK, 0x40000)
        guest.mem_map(STOP, 4096)
        for address, width, value in spec['writes']:
            guest.mem_write(address, value.to_bytes(width, 'little'))
        entry, reference, order = (spec[key] for key in ('entry', 'reference', 'order'))
        registers = {'eax': reference if entry == 0x27f9c0 else order & 0xffff,
                     'ecx': order & 0xffff, 'ebx': 0xcafe0000}
        frame = [STOP]
        if entry == 0x20b3e0:
            frame += [reference, order & 0xffff, spec['force']]
        if entry == 0x29b450:
            frame = [0x20b28a, reference]
        guest.mem_write(STACK, struct.pack(f'<{len(frame)}I', *frame))
        if entry == 0x29b450:
            # Use the real caller return PC as the stop boundary on this leaf.
            spec = dict(spec, stop=spec['stop'] if spec['stop'] != STOP else 0x20b28a)
        guest.reg_write(reg.UC_X86_REG_ESP, STACK)
        guest.reg_write(reg.UC_X86_REG_EFLAGS, 2)
        for name, value in registers.items():
            guest.reg_write(getattr(reg, 'UC_X86_REG_' + name.upper()), value)
        return spec, guest, registers

    def physical(self, guest, registers, entry, stop):
        scratch = self.scratch
        asm = [f'.section .original,"ax"\n.incbin "{scratch / "text.bin"}"']
        layout = [f'.original {self.text.va:#x} : {{ *(.original) }}']
        sections = [(s.va, s.vsize) for s in self.image.sections if s.name != '.text']
        for i, (address, size) in enumerate([*sections, (BANK, 0x40000)]):
            data = scratch / f'bank-{i}.bin'
            data.write_bytes(bytes(guest.mem_read(address, size)))
            asm.append(f'.section .bank{i},"aw"\n.incbin "{data}"')
            layout.append(f'.bank{i} {address:#x} : {{ *(.bank{i}) }}')
        asm.append('.section .stop,"ax"\nint3')
        layout.append(f'.stop {STOP:#x} : {{ *(.stop) }}')
        setup = '\n '.join(f'mov ${value},%{name}' for name, value in registers.items())
        asm.append(f'.code32\n.section .bridge,"ax"\n.globl _start\n_start:\n fninit\n'
                   f' mov ${STACK},%esp\n {setup}\n int3\n jmp *entry\n.balign 4\nentry: .long {entry}\n')
        layout.append('.bridge 0x70000000 : { *(.bridge) }')
        source, link, obj, program, result = [scratch / n for n in
            ('reference.s', 'layout.ld', 'reference.o', 'reference', 'retained.bin')]
        source.write_text('\n'.join(asm))
        link.write_text('ENTRY(_start)\nSECTIONS {\n' + '\n'.join(layout) + '\n}\n')
        subprocess.run(['as', '--32', source, '-o', obj], check=True, capture_output=True)
        subprocess.run(['ld', '-melf_i386', '-T', link, obj, '-o', program], check=True, capture_output=True)
        subprocess.run([self.observer, program, hex(stop), '1', hex(BANK), hex(SIZE), result],
                       check=True, capture_output=True)
        return result.read_bytes()[8:]

    def execute(self, spec):
        spec, guest, registers = self.initial(spec)
        entry, stop = spec['entry'], spec['stop']
        physical = self.physical(guest, registers, entry, stop)
        events, stores = [], []
        child = None

        def at_instruction(_guest, address, _width, _data):
            nonlocal child
            if address != stop:
                return
            sp = guest.reg_read(reg.UC_X86_REG_ESP)
            frame = struct.unpack('<3I', bytes(guest.mem_read(sp, 12)))
            if address == 0x20b150:
                child = dict(entry=address, continuation=frame[0], squad=frame[1],
                             force=frame[2] & 0xff, order=guest.reg_read(reg.UC_X86_REG_EBX) & 0xffff)
            if address == 0x211690:
                child = dict(entry=address, continuation=frame[0], expression=frame[1], flag=frame[2],
                             script_rows=guest.reg_read(reg.UC_X86_REG_ECX),
                             script_index_times_five=guest.reg_read(reg.UC_X86_REG_EAX))
            guest.emu_stop()

        def access(_guest, kind, address, width, value, _data):
            if not any(lo <= address and address + width <= lo + size for lo, size in REGIONS):
                return
            before = int.from_bytes(guest.mem_read(address, width), 'little')
            if kind == UC_MEM_READ:
                events.append(['r', address, width, before])
            else:
                value &= (1 << (8 * width)) - 1
                events.append(['w', address, width, value])
                stores.append([guest.reg_read(reg.UC_X86_REG_EIP), address, width, before, value])

        guest.hook_add(UC_HOOK_CODE, at_instruction)
        guest.hook_add(UC_HOOK_MEM_READ | UC_HOOK_MEM_WRITE, access)
        guest.emu_start(entry, STOP, count=10000)
        assert guest.reg_read(reg.UC_X86_REG_EIP) == stop, spec['name']
        assert bytes(guest.mem_read(BANK, SIZE)) == physical, spec['name']
        return dict(spec, events=events, stores=stores, child=child,
                    physical_sha256=hashlib.sha256(physical).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--fixture', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--verify', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve(strict=True)
    image = Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    cache = Cache(MAP)
    assert hashlib.file_digest(cache.stream, 'sha256').hexdigest() == MAP_PIN
    reference = Reference(image, scratch)
    cases = [reference.execute(spec) for spec in declared_cases(cache)]
    fixture = dict(original_xbe_sha256=NEW_PIN, cairo_map_sha256=MAP_PIN,
                   instruction_patches=[], supplied_dependency_returns=[],
                   original_backend='physical-i386-retained-bank-and-unicorn-source-accesses', cases=cases)
    encoded = json.dumps(fixture, sort_keys=True, separators=(',', ':')) + '\n'
    if args.verify:
        assert args.fixture.read_text() == encoded, 'Original group orders fixture changed'
    else:
        assert not args.fixture.exists()
        args.fixture.write_text(encoded)
    report = dict(passed=True, scratch=str(scratch), physical_cases=len(cases),
                  squad_boundaries=sum(c['stop'] == 0x20b150 for c in cases),
                  script_boundaries=sum(c['stop'] == 0x211690 for c in cases),
                  source_accesses=sum(len(c['events']) for c in cases),
                  source_stores=sum(len(c['stores']) for c in cases),
                  fixture_sha256=hashlib.sha256(encoded.encode()).hexdigest(),
                  retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
