#!/usr/bin/env python3
"""Execute the unchanged Xbox TU1.5 sniper ricochet branch on authored rows."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from oracle_smg_firing_1_1 import Cache, ROOT, Xbe
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_MEM_WRITE, UC_MODE_32, Uc
from unicorn import x86_const as xc

START, STOP = 0x100406, 0x10050B
STACK, BODY, COLLISION, ROW, INCOMING, ACCUMULATOR = (0x02000000 + i * 0x1000 for i in range(6))
GP_NAMES = ('EAX', 'ECX', 'EDX', 'EBX', 'ESP', 'EBP', 'ESI', 'EDI')
GP = tuple(getattr(xc, f'UC_X86_REG_{name}') for name in GP_NAMES)
XMM = tuple(getattr(xc, f'UC_X86_REG_XMM{i}') for i in range(8))
INITIAL_GP = (0, 0x21324354, 0x31425364, BODY, STACK, COLLISION, ACCUMULATOR, 0x718293A4)
INITIAL_XMM = tuple(sum((0x3F800000 + i * 0x100000 + lane * 0x1000000) << (lane * 32)
                        for lane in range(4)) for i in range(8))
GEOMETRY = (
    ('perpendicular', (1200., 0., 0.), (-1., 0., 0.), (1200., 0., 0.)),
    ('oblique', (960., 720., 0.), (-1., 0., 0.), (956., 730., -0.125)),
    ('oblique_z', (720., 0., -960.), (0., 0., 1.), (720., 0., -960.125)),
    ('three_axis', (800., -800., 400.), (-2./3., 2./3., -1./3.), (801., -803., 400.)),
)
MAP_PINS = {
    'lockout': '14c54046f259842bdac765526e7fe2d991369502041647f47db409ce845987a9',
    'coagulation': '1de37727dbb9c51aa08e03bfea86c0641ad67250dba28c5dcb3ba3dadaaf93fa',
}

# A syscall-only ELF64 fixture enters the host CPU's Linux IA-32 code segment
# without debugger privileges. The wrapper runs outside both original blocks.
HARDWARE_PROBE = r'''
.section .original, "ax"
.code32
.incbin "first.bin"
jmp capture
.org 0x29f
.incbin "bounce.bin"
.section .original_constant, "a"
.incbin "one.bin"
.section .fixture, "aw", @nobits
bank: .skip 0x6000
context: .skip 168
caller_stack: .skip 8
.balign 16
compat_stack: .skip 1024
compat_stack_end:
.text
.code64
.globl _start
_start:
    movq %rsp, caller_stack
    movl $bank, %esi
    movl $0x60a8, %edx
read_input:
    xorl %eax, %eax
    xorl %edi, %edi
    syscall
    testl %eax, %eax
    jle io_error
    addl %eax, %esi
    subl %eax, %edx
    jnz read_input
    pushq $0x23
    pushq $enter_compat
    lretq

.code32
enter_compat:
    movw $0x2b, %ax
    movw %ax, %ds
    movw %ax, %es
    movl $compat_stack_end, %esp
    ldmxcsr context+36
    .irp reg,0,1,2,3,4,5,6,7
    movdqu context+40+16*\reg, %xmm\reg
    .endr
    pushl context+32
    popfl
    movl context, %eax
    movl context+4, %ecx
    movl context+8, %edx
    movl context+12, %ebx
    movl context+20, %ebp
    movl context+24, %esi
    movl context+28, %edi
    movl context+16, %esp
    jmp original_entry
capture:
    movl %eax, context
    movl %ecx, context+4
    movl %edx, context+8
    movl %ebx, context+12
    movl %esp, context+16
    movl %ebp, context+20
    movl %esi, context+24
    movl %edi, context+28
    movl $compat_stack_end, %esp
    pushfl
    popl context+32
    stmxcsr context+36
    .irp reg,0,1,2,3,4,5,6,7
    movdqu %xmm\reg, context+40+16*\reg
    .endr
    pushl $0x33
    pushl $leave_compat
    lret

.code64
leave_compat:
    movq caller_stack, %rsp
    movl $bank, %esi
    movl $0x60a8, %edx
write_output:
    movl $1, %eax
    movl $1, %edi
    syscall
    testl %eax, %eax
    jle io_error
    addl %eax, %esi
    subl %eax, %edx
    jnz write_output
    xorl %edi, %edi
    jmp finish
io_error:
    movl $2, %edi
finish:
    movl $60, %eax
    syscall
.section .note.GNU-stack,"",@progbits
'''


def sha(value):
    return hashlib.sha256(value).hexdigest()


def vec_bits(values):
    return list(struct.unpack('<3I', struct.pack('<3f', *values)))


def lanes(value):
    return list(struct.unpack('<4I', value.to_bytes(16, 'little')))


def label_address(address):
    for name, base in (('stack', STACK), ('projectile', BODY), ('incoming', INCOMING),
                       ('accumulator', ACCUMULATOR)):
        if base <= address < base + 0x1000:
            return name, address - base
    raise AssertionError(f'Unexpected write at {address:08x}')


def run_case(image, response, raw, velocity, normal, accumulator, scale, seed_xmm5=False, stop=STOP):
    cpu = Uc(UC_ARCH_X86, UC_MODE_32)
    code_page = START & ~0xFFF
    cpu.mem_map(code_page, 0x1000)
    cpu.mem_write(code_page, image.read(code_page, 0x1000))
    cpu.mem_map(0x46A000, 0x1000)
    cpu.mem_write(0x46A000, image.read(0x46A000, 0x1000))
    cpu.mem_map(STACK, 0x6000)
    cpu.mem_write(STACK + 0x14, struct.pack('<I', ROW))
    cpu.mem_write(STACK + 0x238, struct.pack('<I', INCOMING))
    cpu.mem_write(ROW, raw)
    cpu.mem_write(COLLISION + 0x28, struct.pack('<3f', *normal))
    cpu.mem_write(INCOMING, struct.pack('<3f', *velocity))
    cpu.mem_write(ACCUMULATOR, struct.pack('<3f', *accumulator))
    cpu.mem_write(BODY + 0x188, struct.pack('<I', scale))
    gp_input = (0xDEAD0000 | response, *INITIAL_GP[1:])
    xmm_input = list(INITIAL_XMM)
    if not seed_xmm5:
        # FFFB9 clears xmm5 before the admitted original response uses it.
        xmm_input[5] = 0
    for reg, value in zip(GP, gp_input):
        cpu.reg_write(reg, value)
    for reg, value in zip(XMM, xmm_input):
        cpu.reg_write(reg, value)
    cpu.reg_write(xc.UC_X86_REG_EFLAGS, 0x202)
    cpu.reg_write(xc.UC_X86_REG_MXCSR, 0x1f80)
    trace, stores = [], []

    def code(_, pc, size, unused):
        assert START <= pc < STOP or pc in (0x1006A5, 0x1006A9)
        assert image.read(pc, size) == bytes(cpu.mem_read(pc, size))
        trace.append(pc)

    def store(_, access, address, size, value, unused):
        assert size == 4
        region, offset = label_address(address)
        stores.append(dict(pc=cpu.reg_read(xc.UC_X86_REG_EIP), region=region,
                           offset=offset, bits=value & 0xffffffff))

    cpu.hook_add(UC_HOOK_CODE, code)
    cpu.hook_add(UC_HOOK_MEM_WRITE, store)
    cpu.emu_start(START, stop, count=128)
    assert cpu.reg_read(xc.UC_X86_REG_EIP) == stop and 0x100418 in trace
    assert (0x100410 in trace) == (response == 5)
    if stop == STOP:
        assert 0x100508 in trace and len(stores) == 9 + (response == 5)
    read = lambda address, count: list(struct.unpack(f'<{count}I', cpu.mem_read(address, count * 4)))
    return dict(input=dict(incoming_bits=vec_bits(velocity), normal_bits=vec_bits(normal),
                           accumulator_bits=vec_bits(accumulator), projectile_scale_bits=scale,
                           parallel_friction_bits=struct.unpack_from('<I', raw, 0x50)[0],
                           perpendicular_friction_bits=struct.unpack_from('<I', raw, 0x54)[0],
                           response=response, gp=list(gp_input), xmm=[lanes(value) for value in xmm_input],
                           flags=0x202, mxcsr=0x1f80),
                expected=dict(incoming_bits=read(INCOMING, 3), accumulator_bits=read(ACCUMULATOR, 3),
                              projectile_scale_bits=read(BODY + 0x188, 1)[0], trace=trace, stores=stores,
                              gp=[cpu.reg_read(reg) for reg in GP],
                              xmm=[lanes(cpu.reg_read(reg)) for reg in XMM],
                              flags=cpu.reg_read(xc.UC_X86_REG_EFLAGS), mxcsr=cpu.reg_read(xc.UC_X86_REG_MXCSR)))


def check_hardware_cases(image, cases, scratch, stop=STOP):
    assert os.uname().machine == 'x86_64' and os.uname().sysname == 'Linux'
    scratch.mkdir()
    (scratch / 'first.bin').write_bytes(image.read(START, stop - START))
    (scratch / 'bounce.bin').write_bytes(image.read(0x1006A5, 10))
    (scratch / 'one.bin').write_bytes(image.read(0x46A0D0, 4))
    (scratch / 'wrapper.S').write_text(HARDWARE_PROBE)
    commands = [
        ['as', '--64', 'wrapper.S', '-o', 'wrapper.o'],
        ['ld', '-m', 'elf_x86_64', '--section-start=.original=0x100406',
         '--section-start=.original_constant=0x46a0d0', '--section-start=.fixture=0x2000000',
         '--section-start=.text=0x3000000', '--defsym', 'original_entry=0x100406',
         'wrapper.o', '-o', 'original-ricochet'],
    ]
    for command in commands:
        subprocess.run(command, cwd=scratch, check=True)
    regions = dict(stack=STACK, projectile=BODY, incoming=INCOMING, accumulator=ACCUMULATOR)
    precision_cases = 0
    for case in cases:
        seed, expected = case['input'], case['expected']
        bank = bytearray(0x6000)
        operands = (
            (STACK + 0x14, (ROW,)), (STACK + 0x238, (INCOMING,)),
            (ROW + 0x50, (seed['parallel_friction_bits'], seed['perpendicular_friction_bits'])),
            (BODY + 0x188, (seed['projectile_scale_bits'],)), (COLLISION + 0x28, seed['normal_bits']),
            (INCOMING, seed['incoming_bits']), (ACCUMULATOR, seed['accumulator_bits']),
        )
        for address, values in operands:
            struct.pack_into(f'<{len(values)}I', bank, address - STACK, *values)
        context = struct.pack('<42I', *seed['gp'], seed['flags'], seed['mxcsr'],
                              *(lane for reg in seed['xmm'] for lane in reg))
        result = subprocess.run(['./original-ricochet'], cwd=scratch, input=bank + context,
                                stdout=subprocess.PIPE, check=True).stdout
        assert len(result) == len(bank) + len(context)
        for store in expected['stores']:
            offset = regions[store['region']] + store['offset'] - STACK
            struct.pack_into('<I', bank, offset, store['bits'])
        assert result[:len(bank)] == bank
        gp_and_control = struct.unpack_from('<10I', result, len(bank))
        assert list(gp_and_control[:8]) == expected['gp'] and gp_and_control[8] == expected['flags']
        actual_xmm = list(struct.iter_unpack('<4I', result[len(bank) + 40:]))
        assert [list(reg) for reg in actual_xmm] == expected['xmm']
        actual_mxcsr = gp_and_control[9]
        # Unicorn omits the precision sticky bit for these inexact SSE cases.
        # Keep and compare the complete physical IA-32 control/status packet.
        assert actual_mxcsr ^ expected['mxcsr'] in (0, 1 << 5)
        precision_cases += actual_mxcsr != expected['mxcsr']
        expected['unicorn_mxcsr'] = expected['mxcsr']
        expected['mxcsr'] = actual_mxcsr
    return dict(x86_64_linux_ia32_compatibility_segment=True, verified_memory_gp_xmm_eflags_cases=len(cases),
                unicorn_precision_flag_differences=precision_cases, commands=commands,
                scratch=str(scratch), retained_large_artifacts=[])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, default=NEW_DEFAULT)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    assert scratch.is_dir(), 'Run through tools/run_test.py'
    image = Xbe(args.xbe)
    assert sha(image.data) == NEW_PIN
    assert image.read(0x46A0D0, 4) == struct.pack('<f', 1.)
    authored, cases = [], []
    for map_name, pin in MAP_PINS.items():
        cache = Cache(ROOT / 'assets/disc/maps' / f'{map_name}.map')
        try:
            assert sha(cache.data) == pin
            globals_tag = next(tag for tag in cache.tags.values() if tag['group'] == 'matg')
            materials = cache.block(globals_tag['offset'] + 0x150, 0xB4)
            for rifle, projectile, response in (('sniper_rifle', 'sniper_bullet', 5),
                                                 ('beam_rifle', 'beam_rifle_beam', 4)):
                tag = next(tag for tag in cache.tags.values() if tag['group'] == 'proj' and
                           tag['name'].split('\\')[-1] == projectile)
                base = tag['offset']
                assert cache.u(base + 0xBC) == 0x20
                assert cache.f(base + 0x17C) == 1200. == cache.f(base + 0x180)
                assert cache.f(base + 0xE0) == 120.
                for offset in cache.block(base + 0x19C, 0x58):
                    if cache.h(offset + 2) != response:
                        continue
                    material = cache.h(offset + 0x10)
                    sid = cache.u(materials[material]) & 0xFFFF
                    name = cache.text(cache.u(368) + cache.u(cache.u(364) + sid * 4))
                    raw = bytes(cache.data[offset:offset + 0x58])
                    assert cache.f(offset + 0x18) == cache.f(offset + 0x50) == cache.f(offset + 0x54) == 0.
                    authored.append(dict(map=map_name, rifle=rifle, projectile_datum=tag['datum'],
                                         material=material, name=name, offset=offset, response=response,
                                         original_row=raw.hex()))
                    for geometry, velocity, normal, accumulator in GEOMETRY:
                        case = run_case(image, response, raw, velocity, normal, accumulator, 0x3F400000)
                        case.update(map=map_name, rifle=rifle, material=name, geometry=geometry)
                        cases.append(case)
        finally:
            cache.data.close()
            cache.stream.close()
    # Damping endpoint and nonzero-friction controls exercise the general native arithmetic.
    # These are explicit ABI fixtures, separate from an original shipped sniper tag.
    for response in (4, 5):
        for parallel, perpendicular in ((0., 1.), (1., 0.), (.125, .625), (.2, .3)):
            raw = bytearray(0x58)
            struct.pack_into('<2f', raw, 0x50, parallel, perpendicular)
            velocity, normal, accumulator = GEOMETRY[-1][1:]
            case = run_case(image, response, bytes(raw), velocity, normal, accumulator, 0x3F400000, True)
            case.update(geometry='friction_control', supplied_material_row=True)
            cases.append(case)
    assert len(authored) == 14 and len(cases) == 64
    hardware = check_hardware_cases(image, cases, scratch / 'normal')
    # Capture the original machine state immediately before the x component of
    # the accumulator is stored. The native verifier faults that exact write.
    original_row = bytes.fromhex(authored[0]['original_row'])
    geometry, velocity, normal, accumulator = GEOMETRY[1]
    fault_pc = 0x1004F6
    fault = run_case(image, 5, original_row, velocity, normal, accumulator, 0x3F400000, stop=fault_pc)
    assert len(fault['expected']['stores']) == 5
    fault.update(geometry=geometry, stop_before_pc=fault_pc, write_address=ACCUMULATOR)
    fault_hardware = check_hardware_cases(image, [fault], scratch / 'before-accumulator-write', fault_pc)
    output = dict(schema='halo2-xbox-tu15-sniper-ricochet-v1',
                  scope='Original FFA60 physical response 4/5 branch only. Declared collision and register ABI inputs. No supplied result/callee, full projectile update or live combat.',
                  original_xbe_sha256=NEW_PIN, original_range=[START, STOP],
                  code_sha256=sha(image.read(START, STOP - START) + image.read(0x1006A5, 10)),
                  additional_original_range=[0x1006A5, 0x1006AF], original_map_sha256=MAP_PINS,
                  carries_shipped_instantaneous_projectile_flag=True, original_material_rows=authored,
                  instruction_patches=[], supplied_callees=[], tool_sha256=sha(Path(__file__).read_bytes()),
                  constant_addresses=dict(positive_one=0x46A0D0), gp_order=GP_NAMES,
                  hardware=hardware, cases=cases, store_fault_checkpoint=fault, fault_hardware=fault_hardware)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(output, separators=(',', ':')) + '\n')
    print(json.dumps(dict(path=str(args.output), cases=len(cases), bytes=args.output.stat().st_size)))


if __name__ == '__main__':
    main()
