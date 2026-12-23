#!/usr/bin/env python3
"""Compare TU1.5 texture commands and the shadow frame's geometry table."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile

from mcc_content import MccCache
import native_lens_frame_texture as texture
import native_shadow_frame_table as table
from native_model_marker_lookup_replacements import function
import native_tu15_sse_test_oracle as oracle
import specialize_native_operands as operands

ROOT = Path(__file__).resolve().parents[1]
LENS = ROOT / 'src/rendering/effects/source_lens_draw_tu15_generated.cpp'
SHADOW = ROOT / 'src/rendering/shadows/source_shadow_frame_tu15_generated.cpp'
CONSTRUCTOR = ROOT / 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
PART = ROOT / 'src/rendering/world/native_tu15_command_part_prepare.cpp'
TEST = ROOT / 'tests/native_tu15_render_tables_tests.cpp'
HEADERS = [LENS.parent / 'native_tu15_lens_frame_texture.hpp', SHADOW.parent / 'native_tu15_shadow_frame_table.hpp',
           CONSTRUCTOR.parent / 'native_tu15_render_table_access.hpp']
ZANZIBAR = '2751a31d21e01ff516f4a4300602e101579a7df59364716e884f8f7c28bfa080'
CODE = {
    '1301e0': (468, '5bd97b6c7e79a58320941cd9488ad49edd47d274ffbe3507ca08478626d40c06'),
    '139080': (88, 'd8cc5bae873d59a85fd98c2957e72d53b3dafbf264fbe014552bd8b0d2130836'),
    '4000d0': (104, '7459dccf0b3e4db3260a359dc8013a47537202ac5c602a83472a32a4c716a4e4'),
    '359d0': (177, 'ecefa2d0dc47e064918949dc6144e99c97a30c33405afb7cb64764f67bf91c30'),
    '140e80': (25, '00c41c15914946d0d0a11f7acec8100e1c53fd5833ff664ffed43e7efda3298e'),
    '1e1a0': (191, 'a624bae7fbfdda0b87d5589c07fe6982b18a75982e6c500b75933b4d51c88ca6'),
    '1e8a0': (44, '84f179d47d74ccf2f0944285aa3e0225f542fa1eab441550f88a708aad567b47'),
    '22690': (16, '93b9182275a2fe819cc1f2a5901406f6a570d0495f53fd8df2029fafa99066cf'),
    '140cf0': (82, '4c4db20de2d86fe823bd696aebccfcd3b58e91513c559c1b74744470d49b5cb3'),
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def geometry(path):
    """Stage Zanzibar's authored planes, material visibility and real part rows in scratch."""
    assert sha(path.read_bytes()) == ZANZIBAR
    c = MccCache(path)
    try:
        bsp, = [tag['offset'] for tag in c.tags.values() if tag['group'] == 'sbsp' and tag['offset'] is not None]
        out = bytearray()
        counts = {}
        for name, offset, stride in (('planes', 0x158, 20), ('materials', 0xa4, 32), ('instances', 0x140, 88)):
            rows = c.block(bsp + offset, stride)
            counts[name] = len(rows)
            out.extend(struct.pack('<I', len(rows)))
            for row in rows:
                out.extend(c.data[row:row + stride])
        for name, offset, stride in (('clusters', 0x9c, 176), ('definitions', 0x138, 200)):
            sections = c.block(bsp + offset, stride)
            counts[name] = len(sections)
            counts[name + '_parts'] = 0
            out.extend(struct.pack('<I', len(sections)))
            for section in sections:
                ptr, size, header = (c.u32(section + field) for field in (40, 44, 48))
                parts, = [row for row in c.block(section + 56, 16) if c.u16(row + 4) == 0]
                start, length = ptr + header + 8 + c.u32(parts + 12), c.u32(parts + 8)
                assert ptr >> 30 == 0 and c.u16(parts + 6) == 72 and length % 72 == 0
                assert start + length <= ptr + size <= len(c.data)
                counts[name + '_parts'] += length // 72
                out.extend(struct.pack('<I', length // 72))
                out.extend(c.data[start:start + length])
        assert counts == dict(planes=34, materials=93, instances=62, clusters=55, definitions=19,
                              clusters_parts=254, definitions_parts=29)
        return out, counts
    finally:
        c.close()


def fixture(image):
    for name, (size, digest) in CODE.items():
        assert sha(image.read(int(name, 16), size)) == digest, name
    assert image.read(0x46a0d0, 4) == bytes.fromhex('0000803f')
    assert image.read(0x46a11c, 4) == bytes.fromhex('00000040')
    formats, widths = image.read(0x45c488, 192), image.read(0x45f290, 48)
    assert sha(formats) == '9608e6f2090373a907102257e1f0526cfbb6a0377d0546efd1479071024ffd02'
    lens, shadow, scene = LENS.read_text(), SHADOW.read_text(), CONSTRUCTOR.read_text()
    draw, draw_receipt = operands.specialize(lens)
    world, world_receipt = operands.specialize(shadow)
    owners = set(draw_receipt['native_spatial_owners']) | set(world_receipt['native_frame_owners'])
    expected = texture.OWNERS.keys() | table.OWNERS.keys()
    assert expected <= owners
    for binding, compiled in ((texture, draw), (table, world)):
        assert compiled.count(binding.INCLUDE) == 1
        for name in binding.OWNERS:
            assert binding.DETAIL + '::Frame<WorldState>' in function(compiled, 'run_' + name)
    pool = function(scene, 'run_140cf0')
    assert sha(pool.encode()) == 'bce09a90d9835909c2dd5b39486d0125589b8337c4166297556af1e24de6e424'
    # Reuse the real mip count, integer log and hash pool reset as common
    # services. Only the six changed bodies vary between these two runs.
    lines = [
        'constexpr unsigned char formats[]{' + ','.join(map(str, formats)) + '};',
        'constexpr unsigned char widths[]{' + ','.join(map(str, widths)) + '};',
        'namespace reset {', function(scene, 'selected'), pool, '}',
        'namespace mip {', function(lens, 'selected'), function(lens, 'sign_extend'),
        function(lens, 'run_140e80'), function(lens, 'run_359d0'), '}',
    ]
    for ns in ('original', 'native'):
        lines.append(f'namespace {ns} {{')
        for binding, source, compiled, label in ((texture, lens, draw, 'lens'), (table, shadow, world, 'shadow')):
            lines.extend([f'namespace {label} {{', function(source, 'selected'), function(source, 'sign_extend')])
            if binding is texture:
                lines.append('static void run_359d0(WorldState &s) {call(s,0x359d0,0x1302c0,false,mip::run_359d0);}')
            for name in binding.OWNERS:
                body = function(source if ns == 'original' else compiled, 'run_' + name)
                lines.append(body)
                if name == '139080':
                    lines[-1] = body.replace('void run_', 'void body_', 1)
                    lines.append('static void run_139080(WorldState &s) {call(s,0x139080,0x130233,false,body_139080);}')
                if name == '1e8a0':
                    lines.append('static void dispatch(WorldState &s,Word target,Word site,bool tail) {'
                                 'if(target==0x1e8a0 && !tail)call(s,target,site,tail,run_1e8a0);'
                                 'else if(target==0x140cf0 && tail)call(s,target,site,tail,reset::run_140cf0);'
                                 'else throw std::logic_error("unexpected table dispatch");}')
            lines.append('}')
        lines.append('void run(WorldState &s,Word entry) {switch(entry) {')
        for name in sorted(expected):
            label = 'lens' if name in texture.OWNERS else 'shadow'
            method = 'body_' if name == '139080' else 'run_'
            lines.append(f'case 0x{name}:return {label}::{method}{name}(s);')
        lines.append('default:throw std::logic_error("unexpected render table owner");}}}')
    return '\n'.join(lines), sorted(expected)


def main():
    if not __debug__:
        raise RuntimeError('Validation requires Python assertions')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--cases', type=int, default=4096)
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--negative-control', action='store_true')
    parser.add_argument('--zanzibar', type=Path, required=True)
    parser.add_argument('--summary', type=Path)
    args = parser.parse_args()
    image = oracle.authenticated_image(args.xbe)
    paths = [LENS, SHADOW, CONSTRUCTOR, PART, TEST, *HEADERS, Path(__file__),
             Path(texture.__file__), Path(table.__file__), Path(oracle.__file__)]
    def hashes():
        return {str(path.relative_to(ROOT)): sha(path.read_bytes()) for path in paths}

    inputs = hashes()
    source, owners = fixture(image)
    records, counts = geometry(args.zanzibar)
    report = dict(inputs=inputs, xbe=oracle.IMAGE_SHA256, code=CODE, zanzibar=ZANZIBAR,
                  bsp=counts, bsp_fields=sha(records), receipt=owners,
                  fixture=sha(source.encode()), options=vars(args).copy(), runs={})
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as temporary:
        work = Path(temporary)
        (work / 'render_tables_fixture.inc').write_text(source)
        (work / 'zanzibar.bin').write_bytes(records)
        binary = work / 'tables'
        flags = ['-O1', '-g0', '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if args.sanitize else ['-O2']
        command = [args.compiler, '-std=c++20', '-ffp-contract=off', '-fno-fast-math', *flags,
                   '-I', str(work), '-I', str(ROOT / 'src'), '-I', str(ROOT / 'include'), str(TEST), str(PART), '-o', str(binary)]
        report['compiler'] = [part.replace(str(work), '$SCRATCH') for part in command]
        subprocess.run(command, cwd=work, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        for mode in ('native', 'reference'):
            current = env.copy()
            if mode == 'reference':
                current['HALO2_REFERENCE_LENS_FRAME_TEXTURE'] = '1'
                current['HALO2_REFERENCE_SHADOW_FRAME_TABLE'] = '1'
            run = subprocess.run([binary, str(args.cases), mode], env=current, cwd=work,
                                 text=True, stdout=subprocess.PIPE, check=True)
            print(mode, run.stdout.strip())
            report['runs'][mode] = json.loads(run.stdout)
        if args.negative_control:
            name = Path('rendering/shadows/native_tu15_shadow_frame_table.hpp')
            changed = work / name
            changed.parent.mkdir(parents=True)
            logic = (ROOT / 'src' / name).read_text()
            assert logic.count('gp[ecx] * 17') == 1
            changed.write_text(logic.replace('gp[ecx] * 17', 'gp[ecx] * 19'))
            subprocess.run(command, cwd=work, check=True)
            run = subprocess.run([binary, '1', 'native'], env=env, cwd=work, text=True,
                                 stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            assert run.returncode == 1 and 'mismatch 45CD0 visible geometry packet' in run.stderr, run.stderr[:500]
            report['negative_control'] = run.stderr[:500]
            print('Incorrect transparent-plane key weighting rejected')
    assert hashes() == inputs, 'A validation input changed while running'
    if args.summary:
        args.summary.parent.mkdir(parents=True, exist_ok=True)
        args.summary.write_text(json.dumps(report, indent=2, default=str) + '\n')


if __name__ == '__main__':
    main()
