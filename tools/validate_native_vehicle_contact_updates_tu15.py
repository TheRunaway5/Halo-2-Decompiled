#!/usr/bin/env python3
"""Compare TU1.5 vehicle contact frames at their original MathState boundaries."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_vehicle_contact_updates_tu15 as binding
import native_tu15_sse_test_oracle as sse
import validate_native_physics_wake_tu15 as frames

ROOT = frames.ROOT
TEST = ROOT / 'tests/native_tu15_vehicle_contact_updates_tests.cpp'
UNITS = [ROOT / 'src/physics/vehicles/physics_vehicle_contact_state_tu15_generated.cpp', ROOT / 'src/physics/physics_phantom_force_tu15_generated.cpp']
INPUTS = [TEST, Path(__file__), Path(binding.__file__), Path(sse.__file__), *UNITS,
          ROOT / 'src/physics/vehicles/native_tu15_vehicle_contact_updates.hpp',
          ROOT / 'src/physics/runtime/native_tu15_body_velocity_frame.hpp',
          ROOT / 'src/physics/runtime/native_tu15_phantom_island.hpp',
          ROOT / 'src/physics/vehicles/physics_vehicle_motion_math_internal.hpp']
CODE_HASH = {'1d9100': (0x8b, '1be54bddec18da4bab056a45bab58fa3b3ccea9919e420814008bdd2fa1640e7')}
CODE = {
    '20fcb0': ('8b008b15d0cb4e0025ffff00008d0c408b42448b4c88088b81b40000008b155cbe52008b4a44558b6c'
               '240825ffff0000578d3c808a442410c1e70503f984c075788b0d90d652005333db56eb038b472083f8'
               'ff750433d2eb138b71448bd081e2ffff0000c1e2060fbf5432023bda7d448b514425ffff0000c1e004'
               '03c38b7482048b158cd652008bc625ffff00008d0480c1e00503424466837808007e130fbe500d3bd5'
               '750be852e401008b0d90d6520043eb995e5b5f5dc20800'),
    '20fd70': ('5355568bf18bc86bc04c0f57c069c9d80000008d8c11100b00008b52048b6a48578b3d104d470003c5'
               '8b2f8d91a00000008bda892b8b6f04896b048b7f08897b08668b3d28d755006689b9b0000000f30f11'
               '8184000000803e00747d668b7e08f30f100d80a146006689b9b00000008d7e188b1f891a8b5f04895a'
               '048b7f08897a08f30f10400cf30f5c46040f2fc876050f28c1eb15f30f10480cf30f5c4e040f2f480c'
               '7605f30f10400cf30f118184000000c781ac000000ffffffff8a462c88417083c6308b1683c1748911'
               '8b46048941048b56088951085f5e5d5bc3'),
    '22e1b0': ('83ec08538bd8b90100000066394b0875408a43103ac17c057f030fbec80fbec03bc8752d8d4c240451'
               '8d54240c525653e8ab010000f30f1043148bcbe83f1c00008b4424048b4c2408505156e89f1c000066'
               'ff4b085b83c408c3'),
    '323a00': '8b4424040f28000f294150c20400',
}


def fixture():
    content = []
    for source in UNITS:
        original = source.read_text()
        output = binding.install(source.name, original)
        if '1d9100' in binding.UNITS[source.name][1]:
            content += [binding.body(original, entry)[0] for entry in ('315c90', '315cb0')]
        for entry, method in binding.UNITS[source.name][1].items():
            content.append(f'void run_{entry}(MathState &);')
            original_body = binding.body(original, entry)[0]
            prefix = binding.prefix(method)
            assert prefix in binding.body(output, entry)[0]
            modified = original.replace(original_body, original_body.replace('&s)', '&s )'))
            try:
                binding.install(source.name, modified)
            except ValueError:
                pass
            else:
                raise AssertionError(f'Changed body {entry} still accepted')
        for entry, method in binding.UNITS[source.name][1].items():
            content += [binding.body(original, entry)[0], f'void update_{entry}(MathState &s) {{' +
                        binding.prefix(method) + '\nthrow std::runtime_error("Vehicle provider refused");\n}']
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
    assert set(CODE) | set(CODE_HASH) == {n for _, entries in binding.UNITS.values() for n in entries}
    for entry, (size, expected) in CODE_HASH.items():
        assert frames.hashlib.sha256(image.read(int(entry, 16), size)).hexdigest() == expected
    for entry, encoded in CODE.items():
        code = bytes.fromhex(encoded)
        if entry == '20fcb0':
            # The short jump at 20FCFB skips three bytes before the loop.
            cut = 0x20fcfd - 0x20fcb0
            assert image.read(0x20fcb0, cut) == code[:cut]
            assert image.read(0x20fd00, len(code) - cut) == code[cut:]
        else:
            assert image.read(int(entry, 16), len(code)) == code
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-Wno-ignored-attributes']
    if args.sanitize:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as private:
        scratch = Path(private)
        (scratch / 'observed.inc').write_text(original)
        binary = scratch / 'contact'
        compiler = os.environ.get('CXX', 'c++')
        subprocess.run([compiler, *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary), str(args.cases)], text=True, cwd=scratch))
        if args.negative_control:
            relative = Path('physics/vehicles/native_tu15_vehicle_contact_updates.hpp')
            private = scratch / relative
            private.parent.mkdir(parents=True)
            text = (ROOT / 'src' / relative).read_text()
            needle = 'gp[ecx] + 0x50, s.xmm[0]'
            assert text.count(needle) == 1
            private.write_text(text.replace(needle, 'gp[ecx] + 0x40, s.xmm[0]'))
            subprocess.run([compiler, *flags, '-I' + str(scratch), '-Iinclude', '-Isrc', str(TEST),
                            '-o', str(binary)], cwd=ROOT, check=True)
            rejected = subprocess.run([str(binary), '2'], cwd=scratch, capture_output=True, text=True)
            assert rejected.returncode and 'mismatch' in rejected.stderr, rejected.stderr[:500]
            result['rejected_changed_store'] = True
    assert before == inputs()
    assert result['compared'] >= args.cases * 10 and result['faults'] and result['children']
    assert result['component_views'] and result['component_reads_native'] < result['component_reads_source']
    if args.cases >= 512:
        # 1D9100 adds 47 sites, the island query 10 and the wake path 18.
        assert result['sites'] == 4 + 61 + 34 + 65 + 34 + 47 + 10 + 18, result
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, cases=args.cases, compiler=compiler, flags=flags, result=result,
                                               image=sse.IMAGE_SHA256, instructions=CODE, instruction_sha256=CODE_HASH),
                                          indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
