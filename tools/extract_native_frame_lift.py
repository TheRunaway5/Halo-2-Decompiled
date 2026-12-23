#!/usr/bin/env python3
"""Extract the untouched no-force TU1.5 path and its installed entry hook."""
import argparse
from pathlib import Path
import re
import tempfile

import native_vehicle_contact_updates_tu15 as binding

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/physics' / binding.PHANTOM
WORLD = ROOT / 'src/physics/physics_phantom_world_tu15_generated.cpp'


def extract(output, xbe):
    canonical = SOURCE.read_text()
    prepared = binding.install(binding.PHANTOM, canonical)
    assert prepared.count('if (!halo2::native_frame_lift::selected(s, services, integer_spill_observed))') == 1
    method = binding.body(prepared, '1da750')[0]
    prefix = binding.lift_prefix(canonical)
    assert method.count(prefix) == 1 and method.replace(prefix, '') == binding.body(canonical, '1da750')[0]
    groups = binding.lift_groups(canonical)
    sites = []
    world = WORLD.read_text()
    raw = []
    for group in groups:
        identity = '\n'.join(f'{{0x{pc:x}u,0x{pc:x}u}},' for pc, _ in group)
        assert identity in world
        sites.append(identity)
        raw += [line for _, line in group]
        # A populated force list enters another owner. No such execution
        # may be promoted or silently treated as an inactive list.
        raw.append('throw std::runtime_error("Outside the no-force path");')
    body = '\n'.join(raw)
    assert body.count('_mm_mul_ss(') == 2
    body = body.replace('_mm_mul_ss(', 'original_mul_ss(')
    if xbe:
        from native_tu15_sse_test_oracle import authenticated_image
        from hashlib import sha256
        image = authenticated_image(xbe)
        assert sha256(image.read(0x1da750, 0x10a3)).hexdigest() == (
            'a441656d11f4b238d3ee57cfd35618f978a43f29424142e6e38e8e7608f48d7b')
        for pc in (0x1db6ff, 0x1db719):
            assert image.read(pc, 4) == bytes.fromhex('f30f59c8')
        assert image.read(0x1da777, 2) == bytes.fromhex('dff1')
        assert image.read(0x1db70d, 4) == bytes.fromhex('db5c243c')
        assert image.read(0x1db727, 4) == bytes.fromhex('db5c241c')
    spill = re.search(r'^std::uint32_t integer_spill_observed\(MathState &s\) \{.*?^\}', canonical, re.M | re.S)[0]
    assert prefix.count('if (attempt(s, integer_spill_observed, groups)) return;') == 1
    attempt = prefix.replace('if (attempt(s, integer_spill_observed, groups)) return;',
                             'return attempt(s, integer_spill_observed, groups);')
    extend = re.search(r'^std::uint32_t sign_extend\(.*?^\}', canonical, re.M | re.S)[0]
    text = '\n'.join([extend, spill, 'constexpr PhysicsInstructionRemapTu15::Binding map[]{', *sites, '};',
                      'void original(MathState &s) {', body, '}',
                      'bool installed(MathState &s) {', attempt, '}', ''])
    with tempfile.TemporaryDirectory(dir=output.parent) as scratch:
        path = Path(scratch) / output.name
        path.write_text(text)
        path.replace(output)


if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('Requires assertions')
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('support', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('--xbe', type=Path)
    args = p.parse_args()
    extract(args.output, args.xbe)
