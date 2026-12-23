#!/usr/bin/env python3
"""Attach TU1.5 vehicle contact owners to their original compiler inputs."""

import argparse
from hashlib import sha256
import json
from pathlib import Path
import re

INCLUDE = '#include "physics/vehicles/native_tu15_vehicle_contact_updates.hpp"\n'
LIFT = '#include "physics/runtime/native_tu15_frame_lift.hpp"\n'
PHANTOM = 'physics_phantom_force_tu15_generated.cpp'
IDLE_RANGES = (
    (0x1da750, 0x1da7b0), (0x1da87d, 0x1da882), (0x1db698, 0x1db6a7),
    (0x1db6ea, 0x1db739), (0x1db783, 0x1db7f0),
)
UNITS = {
    'physics_vehicle_contact_state_tu15_generated.cpp': (
        '684df02817202d1e5dc18a6d5807b4690c08ea1b90ac3a96f698331d8e0be0b5',
        {'20fcb0': 'visit_contacts', '20fd70': 'assign_contact', '22e1b0': 'release_contact'}),
    'physics_phantom_force_tu15_generated.cpp': (
        '4adc63fbd434ab4ee15b97f6e886b0f7dd3bfd23deb0da85883aa54c822fd666',
        {'323a00': 'set_angular_velocity', '1d9100': 'set_body_angular_velocity'}),
}


def digest(text):
    return sha256(text.encode()).hexdigest()


def body(text, entry):
    return re.search(r'^void run_' + entry + r'\(MathState &s\) \{.*?^\}', text, re.M | re.S)


def lift_groups(text):
    raw = body(text, '1da750')[0]
    rows = [(int(pc, 16), line) for line in raw.splitlines()
            for pc in re.findall(r's\.services\.instruction\(0x(\w+)u\);', line)]
    return [[(pc, line) for pc, line in rows if first <= pc <= last] for first, last in IDLE_RANGES]


def lift_prefix(text):
    groups = lift_groups(text)
    lines = ['    {', '        using namespace halo2::native_frame_lift;']
    names = []
    for group, (first, last) in zip(groups, IDLE_RANGES, strict=True):
        if not group or (group[0][0], group[-1][0]) != (first, last):
            raise ValueError('Missing TU1.5 lift observation range')
        name = f'rows_{first:x}'
        names.append(name)
        rows = ','.join(f'{{0x{pc:x}u,0x{pc:x}u}}' for pc, _ in group)
        lines.append(f'        static constexpr Binding {name}[]{{{rows}}};')
    lines.append('        static constexpr Identity groups[]{' + ','.join(names) + '};')
    lines += ['        if (attempt(s, integer_spill_observed, groups)) return;', '    }']
    return '\n'.join(lines) + '\n'


def prefix(method):
    args = 'run_315c90, run_315cb0' if method == 'set_body_angular_velocity' else ''
    return ('\n    if(halo2::native_vehicle_contact_updates::admitted(s.image))\n'
            f'        return halo2::native_vehicle_contact_updates::Contact{{{{s}}}}.{method}({args});')


def install(name, original):
    expected, methods = UNITS[name]
    # The surrounding dispatch translates the public and required-owner
    # entries. Pin that mapping, the bodies and the execution ABI together.
    if digest(original) != expected:
        raise ValueError(f'TU1.5 vehicle update provider changed: {name}')
    text = original
    for entry, method in methods.items():
        match = body(text, entry)
        if not match:
            raise ValueError(f'Missing vehicle update owner {entry}')
        start = text.index('{', match.start()) + 1
        text = text[:start] + prefix(method) + text[start:]
    if name == PHANTOM:
        entry = 'void run_1da750(MathState &s) {\n'
        if text.count(entry) != 1:
            raise ValueError('Missing TU1.5 lift-force owner')
        route = 'case 0x1da750u:run_1da750(s);break;'
        if text.count(route) != 1 or text.count(' auto bound=services;') != 1:
            raise ValueError('Missing direct TU1.5 lift-force binding')
        text = text.replace(route, 'case 0x1da750u:\n'
                            '    if (!halo2::native_frame_lift::selected(s, services, integer_spill_observed))\n'
                            '        run_1da750(s);\n'
                            '    break;', 1)
        text = LIFT + text.replace(entry, entry + lift_prefix(original), 1)
    return INCLUDE + text


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    text = args.source.read_text()
    output = install(args.source.name, text)
    if args.source.name == PHANTOM:
        from native_frame_turf_forces import install as install_forces
        output, forces = install_forces(text, output)
    receipt = dict(schema='native-operand-specialization-v1', canonical_sha256=digest(text),
                   specialized_sha256=digest(output), native_vehicle_contact_updates=list(UNITS[args.source.name][1]),
                   bindings=[])
    if args.source.name == PHANTOM:
        receipt['native_frame_owners'] = forces
    args.output.parent.mkdir(exist_ok=True, parents=True)
    for path, data in ((args.output, output), (args.output.with_suffix('.operands.json'),
                                              json.dumps(receipt, indent=2) + '\n')):
        if not path.exists() or path.read_text() != data:
            path.write_text(data)
    print(json.dumps(receipt))


if __name__ == '__main__':
    main()
