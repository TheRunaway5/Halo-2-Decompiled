#!/usr/bin/env python3
"""Bind selected TU1.5 MathState callbacks without changing original source."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re

INCLUDE = '#include "physics/runtime/native_tu15_frame_phantom.hpp"\n'
IMAGES = {
    '4fc530babcd5f2c3f870701d0b344665a9b7d7302b7388ee87ab406b717fa679': {
        '1f3460': 'constraint_block', '22d460': 'restore_constraints',
        '2816a0': 'activate_component', '282870': 'activate_pairs'},
    '8ff215b08f47e96a9fcc88663ae9eb9d099b54bc4a1c35367fc09dd8a4197248': {
        '1903a0': 'resolve_reference'},
}
SITE = re.compile(r'^(?:L(\w+): )?if\(s.services.instruction\)s.services.instruction\(0x(\w+)u\); (.*)$', re.M)


def digest(text):
    return sha256(text.encode()).hexdigest()


def body(unit, name):
    signature = f'void run_{name}(MathState &s) {{'
    if unit.count(signature) != 1:
        raise ValueError(f'Changed phantom signature at {name}')
    start = unit.index(signature)
    return unit[start:unit.index('\n}', start) + 2]


def routes(raw):
    for _, site, line in SITE.findall(raw):
        if 's.required(' not in line and 'run_' not in line:
            continue
        push = re.search(rf's.push\(0x{site}u,0x(\w+)u\);', line)
        if not push:
            raise ValueError(f'Changed phantom child at {site}')
        resume = push[1]
        if 'run_' in line:
            action = line[push.end():]
        else:
            literal = re.search(r'const auto target=(0x\w+u);', line)
            action = line[push.end():].removesuffix('}')
            if literal:
                action = action.replace('target', literal[1])
        yield site, resume, action


def bind(raw, name, method):
    sites = SITE.findall(raw)
    if sites[0][1] != name:
        raise ValueError(f'Changed phantom entry at {name}')
    last = sites[-1][1]
    frame = 'Phantom'
    if name == '1903a0':
        frame = 'VehicleReference<' + ','.join('0x' + pc + 'u' for _, pc, _ in sites) + '>'
    edges, labels = [], []
    current = raw
    for site, resume, action in routes(raw):
        edges.append(f'            case 0x{site}u: {action} return;')
        labels.append(f'    case 0x{resume}u: goto L{resume};')
        instruction, = (m for m in SITE.finditer(current) if m[2] == resume)
        if not instruction[1]:
            current = current[:instruction.start()] + f'L{resume}: ' + current[instruction.start():]
    prefix = [
        f'    switch (halo2::native_frame_callbacks::run(s, 0x{name}u, 0x{last}u,',
        '        [](MathState& s, std::uint32_t pc, std::uint32_t target) {',
        '            switch (pc) {',
        *edges,
        '            default: throw std::logic_error("Unbound phantom callback");',
        '            }',
        f'        }}, &halo2::native_frame_callbacks::{frame}::{method})) {{',
        '    case 0: return;',
        *labels,
        '    case 0xffffffffu: break;',
        '    default: throw std::logic_error("Unbound phantom continuation");',
        '    }',
    ]
    return current.replace('{\n', '{\n' + '\n'.join(prefix) + '\n', 1)


def install(canonical):
    methods = IMAGES.get(digest(canonical))
    if not methods:
        raise ValueError('Unknown phantom or vehicle callback image')
    prepared = canonical
    for name, method in methods.items():
        if canonical.count(f'case 0x{name}u:run_{name}(s);break;') != 1:
            raise ValueError(f'Changed phantom root {name}')
        raw = body(canonical, name)
        prepared = prepared.replace(raw, bind(raw, name, method), 1)
    return INCLUDE + prepared, methods


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    if args.source.resolve() == args.output.resolve():
        parser.error('Generated callback output must differ from canonical source')
    raw = args.source.read_text()
    prepared, methods = install(raw)
    if args.source.name == 'physics_vehicle_constraint_cleanup_tu15_generated.cpp':
        from native_frame_turf_forces import install as install_forces
        prepared, active = install_forces(raw, prepared)
        methods = {**methods, **active}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(prepared)
    receipt = dict(canonical_sha256=digest(raw), specialized_sha256=digest(prepared),
                   native_frame_owners=methods)
    args.output.with_suffix('.operands.json').write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
