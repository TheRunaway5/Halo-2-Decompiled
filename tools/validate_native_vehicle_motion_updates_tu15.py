#!/usr/bin/env python3
"""Compare TU1.5 vehicle motion updates at their original MotionState boundaries."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_vehicle_motion_update_replacements as binding
import native_physics_wake_replacements as wake
import specialize_native_operands as compiler
import native_tu15_sse_test_oracle as sse
import validate_native_physics_wake_tu15 as frames

ROOT = frames.ROOT
TEST = ROOT / 'tests/native_tu15_vehicle_motion_updates_tests.cpp'
SOURCE = ROOT / 'src/physics/vehicles/physics_vehicle_motion_generated.cpp'
INPUTS = [TEST, Path(__file__), Path(binding.__file__), Path(sse.__file__), SOURCE,
          Path(wake.__file__), Path(compiler.__file__),
          ROOT / 'src/physics/vehicles/native_tu15_vehicle_motion_updates.hpp',
          ROOT / 'src/physics/vehicles/physics_vehicle_runtime_internal.hpp',
          ROOT / 'src/physics/vehicles/physics_vehicle_motion_internal.hpp',
          ROOT / 'src/physics/runtime/native_tu15_committed_store.hpp',
          ROOT / 'src/physics/runtime/native_tu15_observed_contact_frame.hpp',
          ROOT / 'tests/native_tu15_observed_frame_cases.hpp']
# The tuple records the verified TU1.5 address, extent and digest of each
# contiguous instruction range.
CODE = {
    '143860': [(0x144bf0, 178, '70cf324ebfbc402707aea406b727572e20f05ce229f897701a817af46691878a')],
    '321070': [(0x324be0, 86, '0394d6eb9e8bd1021c4cfbe2ebfec61268852cec9a78f7dfda13b0bbd15d0da3')],
    '1d3580': [(0x1d7e40, 382, 'c73fadb36e2c401d775ea02d6a9166339065562057822f3a77c760b22f7f6f3d')],
    '1d34b0': [(0x1d7d70, 204, 'f5fac4c35488d127316b729b9197e2bc7b4ab2919074ab2fd8a083acb36adf04')],
    '1d4510': [(0x1d8dd0, 135, 'd22908f448d060e80ae33b98f385c8b74c0e56d942ec2f2545e7fe2d13059ab4')],
    '1d45a0': [(0x1d8e60, 74, 'f2db6b8206cbd4f2693f6a3d92e70a0652bbb605c752e924fba5636dc83113e2')],
    '3115f0': [(0x3150e0, 30, '2da39a90e65811984c5e0f8fd8f9aac93025c86fbbe16631b5e1e0682744d3bb')],
    '3210d0': [(0x324c40, 68, '5c85e59eaf1f559cb61a10f34b6e7b56981bf26ca812bdb7a2a78682c39610a4')],
    '2b3e0': [(0x2b3e0, 85, '2b76d0198ab702f8525952445b52b94277922873ef983872379ad87b6fa7eae5')],
    'a8380': [(0xb17d0, 105, '07ff71adb2de16ba18770b20bba46a29188b2b6ee686962ec47dd4a07002ba1e')],
    '1442f0': [(0x145680, 106, 'a6c162de07d3036d5b053b2d7a60038ad192ee7d907f9022008c67279a1d21dd')],
    'bb050': [(0xbc190, 103, 'df88335ee9ffef91a59fbb6c982fc023a5d0e5a8ca8b7b36ff0ad1249f903780')],
    'f7650': [(0xf8570, 72, '2aad6c87bb1fd21b944282bb4bc211b592107be6f8b8093bf91e03bc93f5039e')],
    'f8210': [(0xf9130, 157, '0f56769c476a2d490362eb64956896516e8b7621b698fbba578d5b0433b25697'),
              (0xf91d0, 148, '30bbc706b76de32d137ab14ff0118e13b5acfeaf2b084a2db38c1528984d2aad')],
    'f32c0': [(0xf41e0, 74, '78996a3de1fcab8195c4866f83a109c40b530978d314e0ef61dffc5fa41cde78')],
    'f73b0': [(0xf82d0, 80, '7e5be957d61618e0face165cd22ed1d3faf78943b18ef78615015fea27dbe839')],
    'f2b30': [(0xf3a50, 71, 'feadb45806b3bf02401d40d555fddd297818680412433b4b2e910895a37f6d79')],
    'f7440': [(0xf8360, 209, '83105f5cfa63fc3819e7aa7a4ac91b63359cdb1f247f9e1581cad3a8f7f7df5c')],
    'f7520': [(0xf8440, 301, 'b4c083eef9a40886685877e8f1cd0cdc7eaaebe6670819d2b6d9c9f1d15cb3d2')],
    'f7230': [(0xf8150, 283, 'f4a147f7d3ab8cee9900db37b424185cbcdab1966eb2dabb8c381fdfeef045cd')],
    'f2d80': [(0xf3ca0, 514, '04974a030d790ff62e6c9287f26bb9b7df200c9990fe59c88b277a3cbec57077')],
    'f2f90': [(0xf3eb0, 810, 'aae45442f5939b05fab4143453d8a906f9b7a132c14611f0d437309808883954')],
}


def fixture():
    original = SOURCE.read_text()
    output, entries = binding.install(original, original)
    assert set(entries) == CODE.keys() == binding.METHODS.keys()
    assert binding.install(original, output) == (output, [])
    specialized, _ = compiler.specialize(original)
    raw = {n: wake.body(original, 'MotionState', n)[0] for n in entries}
    # Include the exact canonical selector used for globals, external
    # targets and return addresses. Keep nested calls on their own side.
    start = original.index('std::uint32_t sign_extend(')
    end = original.index('\n}', start) + 2
    content = [original[start:end],
               next(line for line in original.splitlines() if line.startswith('std::uint32_t selected('))]
    for n in entries:
        content += [f'static void run_{n}(MotionState &);', f'void update_{n}(MotionState &);']
    for n in entries:
        prefix = binding.prefix('MotionState', n)
        for data in (output, specialized):
            assert prefix in wake.body(data, 'MotionState', n)[0]
        modified = original.replace(raw[n], raw[n].replace('&s)', '&s )'))
        assert binding.install(modified, modified) == (modified, [])
        assert binding.install(original, modified) == (modified, [])
        for child in entries:
            prefix = prefix.replace('run_' + child, 'update_' + child)
        content += [raw[n], f'void update_{n}(MotionState &s) {{' + prefix +
                    '\nthrow std::runtime_error("Vehicle provider refused");\n}']
    # Compare the otherwise unreachable low clamp in isolation too. The
    # complete entry under test above remains byte-for-byte unchanged.
    selector = raw['f2d80']
    start = selector.index('if(s.services.instruction){s.services.instruction(0xf2f17u);}')
    end = selector.index('Lf2f33:', start)
    suffix = selector[start:end].replace('goto Lf2f33;', 'return;')
    content += ['static void run_f2f17(MotionState &s) {\n' + suffix + '\n}',
                'void update_f2f17(MotionState &s) {'
                'halo2::native_vehicle_motion_updates::Gear{{s}}.upshift();}']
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
        binary = scratch / 'motion'
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary), str(args.cases)], text=True, cwd=scratch))
        if args.negative_control:
            relative = Path('physics/vehicles/native_tu15_vehicle_motion_updates.hpp')
            private = scratch / relative
            private.parent.mkdir(parents=True)
            text = (ROOT / 'src' / relative).read_text()
            needle = '0x324c7b, gp[eax] + 0x28, 4, gp[ecx]'
            assert text.count(needle) == 1
            private.write_text(text.replace(needle, '0x324c7b, gp[eax] + 0x28, 4, ~gp[ecx]'))
            subprocess.run(['c++', *flags, '-I' + str(scratch), '-Iinclude', '-Isrc', str(TEST),
                            '-o', str(binary)], cwd=ROOT, check=True)
            rejected = subprocess.run([str(binary), '2'], cwd=scratch, capture_output=True, text=True)
            assert rejected.returncode and 'mismatch' in rejected.stderr, rejected.stderr[:500]
            result['rejected_changed_store'] = True
    assert before == inputs()
    assert result['compared'] >= args.cases * 46 and result['faults'] and result['children']
    if args.cases >= 512:
        assert result['entry_sites'] == 1130 and result['sites'] == 1132, result
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, cases=args.cases, flags=flags, result=result,
                                               image=sse.IMAGE_SHA256, instructions=CODE),
                                          indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
