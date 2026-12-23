#!/usr/bin/env python3
"""Compare TU1.5 contact notifications at their original ObservedWorldState boundaries."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_world_contact_notification_replacements as binding
import native_physics_wake_replacements as wake
import specialize_native_operands as compiler
import native_tu15_sse_test_oracle as sse
import validate_native_physics_wake_tu15 as frames

ROOT = frames.ROOT
TEST = ROOT / 'tests/native_tu15_contact_notification_tests.cpp'
SOURCE = ROOT / 'src/physics/runtime/physics_world_runtime_generated.cpp'
INPUTS = [TEST, Path(__file__), Path(binding.__file__), Path(sse.__file__), SOURCE,
          Path(wake.__file__), Path(compiler.__file__),
          ROOT / 'src/physics/runtime/native_tu15_contact_notifications.hpp',
          ROOT / 'src/physics/runtime/native_tu15_observed_contact_frame.hpp',
          ROOT / 'tests/native_tu15_observed_frame_cases.hpp']
# The tuple records the verified TU1.5 address, extent and digest of each
# contiguous instruction range.
CODE = {
    '31c350': [(0x31fee0, 74, 'cfb7a5c78fdf0bec55f9b1a7dc560c9caff09b840987819784823f49d5c3d60a'),
               (0x31ff30, 27, 'e2f4029da0fefb9e3ab17abf751e20a43353927a10281cdb8f11106f50d4f098')],
    '31e940': [(0x3224d0, 29, 'b8fdb2377394c0a60716cac6a489bc9dc2025784bc3e3e676be3e29dcfe9d590'),
               (0x3224f0, 98, '3980557aeffd315161c4ff1e1e21af3cbef66cd3f424e7c7fcd92cd4f5f6f739')],
    '31f400': [(0x322f70, 166, '9c2b99fe5bb7c28dab3dc19a72286681bb8f45cdc019893d7b8b189ac30c1700')],
    '31c520': [(0x3200b0, 68, '157cb36eabbf89c20536805d4e05fbf4607d56232b17eb245d962c19c43228cc')],
    '2297d0': [(0x22e0d0, 224, '63ca5b81ba09b09455cc7f04a1420c2407d86c7cb0ed22156783638e402abbf4')],
    '208fb0': [(0x20d8b0, 140, '974d07969f25908711078a50bc97a03b709438531c4e34ad38575fabaa247210')],
    '2ef680': [(0x2f3140, 69, '6ee4e1c15607f919c9acaf83de4865bae72373d92ded7f7eeeca2c9272a6f30d')],
    '2f48a0': [(0x2f8300, 172, 'ba466449385453e2994d84a0c5ceb5509fb31b997354938a1c3846f0b63059cd')],
    '2e13b0': [(0x2e4eb0, 117, 'a5cab67294e4566f2e198cd470f161b99a822b7633a4abaf892b424478703abe')],
    '27e4a0': [(0x281f10, 249, '067f961e7fe1a6c1a7f93fb14de54b76c719e5eaa02b4440f5556a5d8a95f71e')],
    '1d2cf0': [(0x1d75b0, 42, '3c9b51daf077eaf4ff1a8e0845d4b0f5244a2314d486af8276c5b31ab56966ca')],
    '1d40b0': [(0x1d8970, 135, 'fb5d2c137b2ed10b5ab79a7044b12cabab1dfdcc0833ecff151c9ec2fb61ec6b'),
               (0x1d89f5, 32, '4b7b71d145c3d87c83859ff774ee542ae22f7ff354b4ec3dad907164902d3268')],
}


def fixture():
    original = SOURCE.read_text()
    output, entries = binding.install(original, original)
    assert set(entries) == CODE.keys() == binding.METHODS.keys()
    assert binding.install(original, output) == (output, [])
    specialized, _ = compiler.specialize(original)
    raw = {n: wake.body(original, 'ObservedWorldState', n)[0] for n in entries}
    # Include the exact canonical selector used for globals, external
    # targets and return addresses. Keep nested calls on their own side.
    start = original.index('std::uint32_t sign_extend(')
    end = original.index('\n}', start) + 2
    observation = original[original.index('struct ObservedWorldState '):
                           original.index('// END authenticated physics world observation addresses')]
    content = [observation, original[start:end],
               next(line for line in original.splitlines() if line.startswith('std::uint32_t selected('))]
    for n in entries:
        content += [f'static void run_{n}(ObservedWorldState &);', f'void update_{n}(ObservedWorldState &);']
    for n in entries:
        prefix = binding.prefix('ObservedWorldState', n)
        for data in (output, specialized):
            assert prefix in wake.body(data, 'ObservedWorldState', n)[0]
        modified = original.replace(raw[n], raw[n].replace('&s)', '&s )'))
        assert binding.install(modified, modified) == (modified, [])
        assert binding.install(original, modified) == (modified, [])
        for child in entries:
            prefix = prefix.replace('run_' + child, 'update_' + child)
        content += [raw[n], f'void update_{n}(ObservedWorldState &s) {{' + prefix +
                    '\nthrow std::runtime_error("World provider refused");\n}']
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
        binary = scratch / 'notifications'
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary), str(args.cases)], text=True, cwd=scratch))
        if args.negative_control:
            relative = Path('physics/runtime/native_tu15_contact_notifications.hpp')
            private = scratch / relative
            private.parent.mkdir(parents=True)
            text = (ROOT / 'src' / relative).read_text()
            needle = '0x3200d7, gp[ecx] + 12, 4, gp[esi]'
            assert text.count(needle) == 1
            private.write_text(text.replace(needle, '0x3200d7, gp[ecx] + 12, 4, ~gp[esi]'))
            subprocess.run(['c++', *flags, '-I' + str(scratch), '-Iinclude', '-Isrc', str(TEST),
                            '-o', str(binary)], cwd=ROOT, check=True)
            rejected = subprocess.run([str(binary), '2'], cwd=scratch, capture_output=True, text=True)
            assert rejected.returncode and 'mismatch' in rejected.stderr, rejected.stderr[:500]
            result['rejected_changed_store'] = True
    assert before == inputs()
    assert result['compared'] >= args.cases * 48 and result['faults'] and result['children']
    if args.cases >= 512:
        assert result['sites'] == 1186, result
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, cases=args.cases, flags=flags, result=result,
                                               image=sse.IMAGE_SHA256, instructions=CODE),
                                          indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
