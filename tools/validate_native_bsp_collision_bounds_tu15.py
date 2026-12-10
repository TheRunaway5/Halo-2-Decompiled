#!/usr/bin/env python3
"""Compare native BSP collision bounds with unchanged TU1.5 code on x86 hardware."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import struct
import subprocess

import native_world_leaves_replacements as binding
import native_world_leaves_remap_sites as remaps
from specialize_native_operands import specialize


ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/physics/runtime/physics_world_runtime_generated.cpp'
FIXTURE = ROOT / 'tests/native_tu15_bsp_collision_bounds_tests.cpp'
XBE_PIN = '21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd'
XBE_ENTRY = 0x1f7000
XBE_END = 0x1f729f
OUTPUT_BYTES = 220

LINKER = '''
ENTRY(_start)
SECTIONS {
    .original 0x1f7000 : { *(.original) }
    .half 0x46a0cc : { *(.half) }
    .seed_ref 0x474d40 : { *(.seed_ref) }
    .bsp_ref 0x4ecc10 : { *(.bsp_ref) }
    .shape_ref 0x52be74 : { *(.shape_ref) }
    .text 0x08048000 : { *(.text) }
    .rodata : { *(.rodata) }
    . = ALIGN(0x1000);
    .data : { *(.data) }
    .work 0x10000000 (NOLOAD) : { *(.work) }
}
'''

RUNNER = '''
.section .original,"ax"
.incbin "original.bin"
.section .half,"a"
.long 0x3f000000
.section .seed_ref,"aw"
.long fixture+4
.section .bsp_ref,"aw"
.long collision
.section .shape_ref,"aw"
published_shape: .long 0
.section .rodata,"a"
first: .incbin "inputs.bin"
last:
default_mxcsr: .long 0x1f80
.section .data,"aw"
input_cursor: .long first
.section .work,"aw",@nobits
fixture: .skip 0x200
shape: .skip 0x100
collision: .skip 0xe00
stack_base: .skip 0xf00
.section .text,"ax"
.globl _start
_start:
    cld
next_case:
    movl input_cursor,%esi
    movl $fixture,%edi
    movl $55,%ecx
    rep movsl
    movl %esi,input_cursor
    movl fixture,%eax
    movl %eax,collision+0x38
    movl $fixture+28,collision+0x3c
    movl $shape,%edi
    movl $0xabababab,%eax
    movl $12,%ecx
    rep stosl
    ldmxcsr default_mxcsr
    .irp register,0,1,2,3,4,5,6,7
    pxor %xmm\\register,%xmm\\register
    .endr
    movl $0x12345678,%ecx
    movl $0x11223344,%edx
    movl $0x33445566,%ebx
    movl $0x44556677,%ebp
    movl $0x55667788,%esi
    movl $0x66778899,%edi
    movl $stack_base,%esp
    movl $shape,%eax
    call 0x1f7000
    movl %eax,shape+48
    movl %ecx,shape+52
    movl %edx,shape+56
    movl %ebx,shape+60
    movl %esp,shape+64
    movl %ebp,shape+68
    movl %esi,shape+72
    movl %edi,shape+76
    pushfl
    popl shape+80
    andl $0x8d5,shape+80
    stmxcsr shape+84
    movl published_shape,%eax
    movl %eax,shape+88
    .irp register,0,1,2,3,4,5,6,7
    movups %xmm\\register,shape+92+(16*\\register)
    .endr
    movl $4,%eax
    movl $1,%ebx
    movl $shape,%ecx
    movl $220,%edx
    int $0x80
    cmpl $220,%eax
    jne output_error
    cmpl $last,input_cursor
    jne next_case
    xorl %ebx,%ebx
    jmp finish
output_error:
    movl $1,%ebx
finish:
    movl $1,%eax
    int $0x80
.section .note.GNU-stack,"",@progbits
'''


def image_bytes(image, address, width):
    base, _, _, _, _, _, count, table = struct.unpack_from('<8I', image, 0x104)
    for section in range(count):
        start, _, raw, size = struct.unpack_from('<4I', image, table - base + section * 56 + 4)
        if start <= address and address + width <= start + size:
            offset = raw + address - start
            return image[offset:offset + width]
    raise ValueError(f'Address {address:#x} has no file-backed XBE region')


def float_word(value):
    return struct.unpack('<I', struct.pack('<f', value))[0]


def inputs():
    rng = random.Random(0x1f7000)
    special = [0, 1, 0x80000000, 0x807fffff, 0x7f7fffff, 0xff7fffff,
               0x7f800000, 0xff800000, 0x7fc12345, 0xff812345]
    rows = []
    for repetition in range(64):
        for count in [-1, *range(13)]:
            profile = repetition % 4
            seed = [0] * 6
            if profile == 1:
                seed = [float_word(v) for v in [-10, 10, -5, 5, -2, 2]]
            if profile == 2:
                seed = [rng.choice(special) for _ in seed]
            if profile == 3:
                seed = [rng.getrandbits(32) for _ in seed]
            vertices = []
            for _ in range(12):
                values = [float_word(rng.randint(-250, 250) / 16) for _ in range(3)]
                if profile == 2:
                    values = [rng.choice(special) for _ in values]
                if profile == 3:
                    values = [rng.getrandbits(32) for _ in values]
                vertices.extend([*values, rng.getrandbits(32)])
            rows.append(struct.pack('<55I', count & 0xffffffff, *seed, *vertices))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    header = ROOT / 'src/physics/runtime/native_tu15_bsp_collision_bounds.hpp'
    sources = (UNIT, header, header.with_name('native_tu15_world_leaves.hpp'), FIXTURE,
               Path(__file__).resolve(), Path(binding.__file__), *remaps.SOURCES)
    def source_hashes():
        return {str(path.relative_to(ROOT)): sha256(path.read_bytes()).hexdigest() for path in sources}
    initial_hashes = source_hashes()
    image = args.xbe.read_bytes()
    if sha256(image).hexdigest() != XBE_PIN or image_bytes(image, 0x46a0cc, 4) != b'\0\0\0\x3f':
        raise ValueError('Wrong original TU1.5 image or half-extent operand')
    original = image_bytes(image, XBE_ENTRY, XBE_END - XBE_ENTRY)
    canonical = UNIT.read_text()
    specialized, _ = specialize(canonical)
    native_owner = binding.body(specialized, binding.BSP_BOUNDS_NAME)
    if not native_owner or native_owner[0].count(binding.BSP_BOUNDS_PREFIX) != 1:
        raise ValueError('BSP bounds function is not installed in the selected World owner')

    cases = inputs()
    files = {'reference.s': RUNNER, 'reference.ld': LINKER}
    for name, content in files.items():
        (scratch / name).write_text(content)
    (scratch / 'original.bin').write_bytes(original)
    fixture_input = scratch / 'inputs.bin'
    fixture_input.write_bytes(b''.join(cases))
    remaps.write(scratch)

    commands = [
        ['as', '--32', 'reference.s', '-o', 'reference.o'],
        ['ld', '-m', 'elf_i386', '-T', 'reference.ld', 'reference.o', '-o', 'original'],
        [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
         '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'include'), '-I' + str(scratch),
         str(FIXTURE), '-o', 'native'],
    ]
    for command in commands:
        subprocess.run(command, cwd=scratch, check=True)
    reference = subprocess.check_output([scratch / 'original'], cwd=scratch)
    if len(reference) != len(cases) * OUTPUT_BYTES:
        raise ValueError('Physical output does not cover every fixture')
    routes = ('canonical', 'cursor', 'remap')
    for route in routes:
        result = subprocess.check_output([scratch / 'native', fixture_input, route], cwd=scratch)
        if len(result) != len(reference):
            raise ValueError(f'Native {route} output does not cover every fixture')
        for start in range(0, len(reference), OUTPUT_BYTES):
            end = start + OUTPUT_BYTES
            if reference[start:end] != result[start:end]:
                index = start // OUTPUT_BYTES
                expected = struct.unpack('<55I', reference[start:end])
                actual = struct.unpack('<55I', result[start:end])
                differences = [(n, f'{a:08x}', f'{b:08x}') for n, (a, b) in enumerate(zip(expected, actual)) if a != b]
                raise ValueError(f'BSP bounds fixture {index} ({route}): differing words (index, original, native) {differences}')

    if source_hashes() != initial_hashes:
        raise ValueError('BSP bounds proof inputs changed during the run')
    report = {'passed': True, 'cases': len(cases), 'native_routes': list(routes),
              'original_sha256': sha256(original).hexdigest(), 'xbe_sha256': XBE_PIN,
              'output_sha256': sha256(reference).hexdigest(),
              'source_sha256': initial_hashes,
              'compiler': args.compiler, 'owned_scratch': str(scratch), 'retained_large_artifacts': []}
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'PASS: {len(cases)} physical TU1.5 and native BSP bounds cases')


if __name__ == '__main__':
    main()
