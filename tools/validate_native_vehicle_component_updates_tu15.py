#!/usr/bin/env python3
"""Compare TU1.5 vehicle component updates at their original VehicleState boundaries."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_vehicle_component_update_replacements as binding
import native_physics_wake_replacements as wake
import specialize_native_operands as compiler
import native_tu15_sse_test_oracle as sse
import validate_native_physics_wake_tu15 as frames

ROOT = frames.ROOT
TEST = ROOT / 'tests/native_tu15_vehicle_component_updates_tests.cpp'
SOURCE = ROOT / 'src/physics/vehicles/physics_vehicle_update_generated.cpp'
INPUTS = [TEST, Path(__file__), Path(binding.__file__), Path(sse.__file__), SOURCE,
          Path(wake.__file__), Path(compiler.__file__),
          ROOT / 'src/physics/vehicles/native_tu15_vehicle_component_updates.hpp',
          ROOT / 'src/physics/vehicles/physics_vehicle_runtime_internal.hpp',
          ROOT / 'src/physics/runtime/native_tu15_observed_contact_frame.hpp',
          ROOT / 'tests/native_tu15_observed_frame_cases.hpp']
# The tuple records the verified TU1.5 address, extent and digest of each
# contiguous instruction range. F2C2B jumps over padding before the loop.
CODE = {
    '115600': [(0x116520, 76, '7164abbc6c28c7ac829b7b588c680851444d63d3fa2e955839d53731f51dc93c')],
    'bc910': [(0xbda50, 81, '51d76c05d4c7aed976a6c1573d191435434691b7fff343b150e182d30653b0d2')],
    'f2960': [(0xf3880, 89, 'a563614e5fa4d559ef8a744957fdd6f2b1c4ae95bc6ceebb904e10f81bc32890')],
    'baa80': [(0xbbbc0, 200, 'faec8b0f1bbe1510448395fd5e64a278d65cca6c0007a326cb27432f6bf5013a')],
    'b86c0': [(0xb9800, 168, '088e0630d104eac915a404d9ccf7ccdec49b3278f3db103fc81785d2a5b65c60')],
    'f1d00': [(0xf2c20, 13, '53945bf2513d81b17f37bd98f9ba6b9f58ebd90f7483a257ccb3206deb3c744a'),
               (0xf2c30, 15, '8cb95383d3c5befd07fbb62d8dbc27a1df98a23b8fcbc4f26cc31407a1d767aa')],
    'f11a0': [(0xf20c0, 196, '618aec42074f8808bfc86c2890393fb9d357061615f8df887b7b00bb98268ce3')],
    '1105e0': [(0x111500, 75, '807f8674a4df4b3f635300ab7af1379d071a06ea536f4399a113061fc3040d35')],
    'e7e30': [(0xe8d50, 39, 'f103f97e589a1cb1e88160cabfed3d79e56c0150b848987ade75de39d4e8ed25')],
    '208ed0': [(0x20d7d0, 60, '46daff73d067773c0d951490253354b77c35389f33cf4daec79e8ef892e3b8e6')],
}


def fixture():
    original = SOURCE.read_text()
    output, entries = binding.install(original, original)
    assert set(entries) == CODE.keys() == binding.METHODS.keys()
    assert binding.install(original, output) == (output, [])
    specialized, _ = compiler.specialize(original)
    raw = {n: wake.body(original, 'VehicleState', n)[0] for n in entries}
    # Include the exact canonical selector used for globals, external
    # targets and return addresses. Keep nested calls on their own side.
    content = [next(line for line in original.splitlines() if line.startswith('std::uint32_t selected('))]
    for n in entries:
        content += [f'static void run_{n}(VehicleState &);', f'void update_{n}(VehicleState &);']
    for n in entries:
        prefix = binding.prefix('VehicleState', n)
        for data in (output, specialized):
            assert prefix in wake.body(data, 'VehicleState', n)[0]
        modified = original.replace(raw[n], raw[n].replace('&s)', '&s )'))
        assert binding.install(modified, modified) == (modified, [])
        assert binding.install(original, modified) == (modified, [])
        for child in entries:
            prefix = prefix.replace('run_' + child, 'update_' + child)
        content += [raw[n], f'void update_{n}(VehicleState &s) {{' + prefix +
                    '\nthrow std::runtime_error("Vehicle provider refused");\n}']
    return '\n'.join(content)


def inputs():
    return frames.inputs() | {str(p.relative_to(ROOT)): frames.hashlib.sha256(p.read_bytes()).hexdigest()
                              for p in INPUTS}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=4096)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--negative-control', action='store_true')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    before = inputs()
    image = sse.authenticated_image(args.xbe)
    original = fixture()
    for ranges in CODE.values():
        for pc, size, digest in ranges:
            assert frames.hashlib.sha256(image.read(pc, size)).hexdigest() == digest
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-Wno-ignored-attributes']
    if args.sanitize:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as private:
        scratch = Path(private)
        (scratch / 'observed.inc').write_text(original)
        binary = scratch / 'components'
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary), str(args.cases)], text=True, cwd=scratch))
        if args.negative_control:
            relative = Path('physics/vehicles/native_tu15_vehicle_component_updates.hpp')
            private = scratch / relative
            private.parent.mkdir(parents=True)
            text = (ROOT / 'src' / relative).read_text()
            needle = '0xf2c30, gp[ecx], 2, 0xffff'
            assert text.count(needle) == 1
            private.write_text(text.replace(needle, '0xf2c30, gp[ecx], 2, 0xfffe'))
            subprocess.run(['c++', *flags, '-I' + str(scratch), '-Iinclude', '-Isrc', str(TEST),
                            '-o', str(binary)], cwd=ROOT, check=True)
            rejected = subprocess.run([str(binary), '2'], cwd=scratch, capture_output=True, text=True)
            assert rejected.returncode and 'mismatch' in rejected.stderr, rejected.stderr[:500]
            result['rejected_changed_store'] = True
    assert before == inputs()
    assert result['compared'] >= args.cases * 20 and result['faults'] and result['children']
    if args.cases >= 512:
        assert result['sites'] == 332, result
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, cases=args.cases, flags=flags, result=result,
                                               image=sse.IMAGE_SHA256, instructions=CODE),
                                          indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
