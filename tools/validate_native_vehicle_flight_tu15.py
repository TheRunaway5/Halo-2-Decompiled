#!/usr/bin/env python3
"""Compare TU1.5 vehicle flight to its pinned MotionState functions and actual remapping table."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_vehicle_flight as binding
import native_tu15_sse_test_oracle as sse
import specialize_native_operands as compiler

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/physics/vehicles/physics_vehicle_motion_generated.cpp'
WORLD = ROOT / 'src/physics/physics_phantom_world_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_vehicle_flight_tests.cpp'
TOTALS = {'f29c0': 27, 'f5890': 3, 'f5ae0': 36, '1436d0': 10, 'f5e40': 171}


def inputs():
    headers = list(SOURCE.parent.glob('native_tu15_vehicle_flight*.hpp'))
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in [SOURCE, WORLD, TEST, Path(__file__), Path(binding.__file__), Path(sse.__file__),
                      ROOT / 'src/physics/runtime/physics_instruction_remap_tu15.hpp',
                      ROOT / 'tests/native_tu15_frame_misc_harness.hpp', *headers]}


def arithmetic(raw, delta, image, opcodes, expected):
    # Execute the actual register-register SSE instructions. For a memory
    # source, verify opcode and destination and supply the corresponding m32.
    class Mapped:
        @staticmethod
        def read(pc, size):
            return image.read(pc + delta, size)

    count = len(re.findall(r'_mm_(?:add|mul)_ss\(s.xmm\[\d\],s.xmm\[\d\]\)', raw))
    opcodes_here = {}
    code = sse.original_arithmetic(raw, Mapped(), opcodes_here, count)
    opcodes.update({f'{int(k,16)+delta:x}': v for k, v in opcodes_here.items()})

    def memory(match):
        pc, dst, op, src, operand = match.groups()
        at = int(pc, 16) + delta
        encoding = image.read(at, 4)
        assert int(dst) == int(src) and encoding[:3] == bytes.fromhex('f30f58' if op == 'add' else 'f30f59')
        assert encoding[3] >> 6 != 3 and (encoding[3] >> 3) & 7 == int(dst)
        opcodes[f'{at:x}'] = encoding.hex()
        return (match[0].split(' s.xmm', 1)[0] + ' {const auto operand=' + operand + '; '
                'asm volatile("' + op + 'ss %1,%0":"+x"(s.xmm[' + dst + ']):"m"(operand):"memory");}')

    code, memory_count = re.subn(
        r'instruction\(0x([0-9a-f]+)u\);\} s.xmm\[(\d)\]=_mm_(mul|add)_ss\(s.xmm\[(\d)\],'
        r'_mm_set_ss\(f\((r\(s.memory,.*?,4\))\)\)\);', memory, code)
    if count + memory_count != expected:
        raise ValueError(f'Expected {expected} scalar sites, got {count}+{memory_count}')
    return code


def fixtures(work, image):
    raw = SOURCE.read_text()
    result, _ = compiler.specialize(raw)
    authored, names = binding.install(raw, raw)
    assert names == list(binding.PINS)
    assert binding.install(raw, result) == (result, [])
    assert result.count(binding.INCLUDE) == 1
    for key in binding.CONTEXT:
        try:
            binding.install(raw.replace(key, key + ' ', 1), raw)
        except ValueError:
            continue
        raise ValueError('Accepted changed selector or dispatch ' + key)
    selected = next(line for line in raw.splitlines() if line.startswith('std::uint32_t selected('))
    sign = re.search(r'^std::uint32_t sign_extend\(.*?\n\}', raw, re.M | re.S)[0]
    definitions = [selected, sign]
    constants = {}
    vehicle_sites = WORLD.read_text().split(' vehicle_sites={{', 1)[1].split('}};', 1)[0]
    mapped = {int(pc, 16): int(value, 16)
              for pc, value in re.findall(r'^\{0x([0-9a-f]+)u,0x([0-9a-f]+)u\},', vehicle_sites, re.M)}
    opcodes = {}
    all_rows = []
    pairs = []
    # Use the original rotation product in both composed runs so the
    # downstream quaternion receives the live result, including overlap.
    product = binding.owner(raw, '144620')[0]
    for key in binding.sites(product):
        pc = int(key, 16)
        assert mapped[pc] == pc + 0x1390
        all_rows.append((pc, mapped[pc]))
    definitions.append(arithmetic(product, 0x1390, image, opcodes, 45).replace(
        'run_144620', 'rotation_product', 1))
    for name in names:
        body = binding.owner(raw, name)[0]
        bound = binding.owner(result, name)[0]
        if binding.owner(authored, name)[0].split('\n    }', 1)[0] not in bound:
            raise ValueError('Missing installed flight path ' + name)
        changed = raw.replace(body, body.replace('s.', 'z.', 1))
        for a, b in ((changed, raw), (raw, changed)):
            try:
                binding.install(a, b)
            except ValueError:
                continue
            raise ValueError('Changed flight body was admitted ' + name)
        sites = binding.sites(body)
        delta = 0x1390 if name == '1436d0' else 0xf20
        if [pc for pc in mapped if int(sites[0], 16) <= pc <= int(sites[-1], 16)] != [int(k, 16) for k in sites]:
            raise ValueError('Noncontiguous PC table for ' + name)
        for key in sites:
            pc = int(key, 16)
            if mapped[pc] != pc + delta:
                raise ValueError('Changed PC relocation ' + key)
            all_rows.append((pc, mapped[pc]))
        for key in set(re.findall(r'selected\(0x([0-9a-f]+)u,s.image\)', body)):
            value = int(re.search(r'case 0x' + key + r'u:return 0x([a-f0-9]+)u;', selected)[1], 16)
            if 0x400000 <= value < 0x480000:
                constants[value] = int.from_bytes(image.read(value, 4), 'little')
        original = arithmetic(body, delta, image, opcodes, TOTALS[name])
        # Count only the installed provider's outcome. Its retained labels run
        # unchanged, including the remainder of a call that activated tracing.
        bound = bound.replace('case 0:return;', 'case 0:++accepted;return;', 1)
        bound = bound.replace('case 0xffffffffu:break;', 'case 0xffffffffu:++refused;break;', 1)
        bound = re.sub(r'(case 0x[0-9a-f]+u:)goto flight_resume_', r'\1++resumed;goto flight_resume_', bound)
        definitions += [f'namespace flight_{name} {{',
                        original.replace('run_' + name, 'original', 1),
                        bound.replace('run_' + name, 'candidate', 1), '}']
        pairs.append('{0x' + name + 'u,flight_' + name + '::original,flight_' + name + '::candidate}')
    definitions += ['constexpr Pair pairs[]{' + ','.join(pairs) + '};',
                    'constexpr PhysicsInstructionRemapTu15::Binding mapping[]{' +
                    ','.join('{0x%xu,0x%xu}' % p for p in sorted(all_rows)) + '};',
                    'void constants(Memory &m) {']
    for pc, value in sorted(constants.items()):
        definitions.append(f'm.put(0x{pc:x}u,0x{value:x}u);')
    definitions.append('}')
    (work / 'vehicle_flight.inc').write_text('\n'.join(definitions))
    return opcodes, len(all_rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=512)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    if args.cases < 10:
        parser.error('At least 10 cases are needed for the continuation checks')
    before = inputs()
    flags = ['-std=c++20', '-O1' if args.sanitize else '-O2', '-fno-fast-math',
             '-ffp-contract=off', '-frounding-math', '-Wno-ignored-attributes']
    if args.sanitize:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as tmp:
        work = Path(tmp)
        opcodes, sites = fixtures(work, sse.authenticated_image(args.xbe))
        binary = work / 'flight'
        compile_command = [os.environ.get('CXX', 'c++'), *flags, '-Iinclude', '-Isrc', '-I' + str(work),
                           str(TEST), '-o', str(binary)]
        subprocess.run(compile_command, cwd=ROOT, check=True)
        runs = {}
        for mode in ('direct', 'reference'):
            proc = subprocess.run([str(binary), str(args.cases), mode], cwd=ROOT, check=True,
                                  stdout=subprocess.PIPE, text=True)
            runs[mode] = json.loads(proc.stdout)
            print(mode, runs[mode])
    if before != inputs():
        raise RuntimeError('Vehicle flight sources changed during validation')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(passed=True, sources=before, cases=args.cases,
            entries=list(binding.PINS), shared_rotation='144620', sites=sites, opcodes=opcodes, runs=runs,
            compile=compile_command, retained_large_artifacts=[]), indent=2) + '\n')


if __name__ == '__main__':
    main()
