#!/usr/bin/env python3
"""Compare installed body-health publication with both original Xbox images."""

import argparse
import json
import os
from pathlib import Path
import re
import struct
import subprocess

from native_model_marker_lookup_replacements import function
from validate_native_damage_attribution_tu15 import DISC, DISC_PIN
from validate_native_projectile_response_selector_tu15 import (
    CANDIDATE, CPP, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, ROW, STACK,
    Xbe, create_hardware_probe, original_case, sha,
)


OWNER = 'src/gameplay/units/source_damage_delivery_runtime_generated.cpp'
HEADER = 'src/gameplay/units/native_tu15_damage_body_health.hpp'
OBSERVATION = 'src/gameplay/units/native_tu15_damage_tail_observation.hpp'
FRAME, BODY = STACK + 0x800, STACK + 0x1000
START, END, SHIFT = 0xdb33f, 0xdb38e, 0xf50
CALL = re.compile(r'^    native_tu15_damage_body_health::apply\(s,[\s\S]*?}, damage_mulss\);$', re.M)


def controls(floor):
    for index, (health, effect, scale, group, flags) in enumerate((
        (1.7777778, 1., 1., 0, 0), (.7777778, 1., 1., 0, 0),
        (.7777778, 1., 1., 0x80, 0), (.7777778, 1., 1., 0, 0x4000),
        (1., .125, 4., 0, 0x4000), (floor, 0., 1., 0x80, 0),
        (0., -0., 1., 0x80, 0), (.25, -.75, 1., 0, 0),
        (-.25, .25, -0., 0, 0), (1., float('inf'), .5, 0, 0x4000),
        (1., float('nan'), .5, 0x80, 0), (float('nan'), .25, .5, 0, 0x4000),
    )):
        gp = list(INITIAL_GP)
        gp[3:6] = ROW, FRAME, BODY
        xmm = [lane[:] for lane in INITIAL_XMM]
        xmm[0][0], = struct.unpack('<I', struct.pack('<f', effect))
        initial = [(ROW, bytes((group,))), (FRAME + 0x10, struct.pack('<f', scale)),
                   (BODY + 0xec, struct.pack('<f', health)), (BODY + 0x10a, struct.pack('<H', flags))]
        yield f'health_{index}', initial, gp, xmm


def driver(source):
    body = function(source, 'run_da2b0')
    bound, = CALL.findall(body)
    nearest = 'damage_observation_pc(0xda43eu,0xdb38eu,s)'
    assert body.index(nearest) > body.index(bound) and '0xdb35bu' not in body.split('#if 0', 1)[0]
    resolver = function(source, 'damage_observation_pc').replace('ObservedDamageState', 'WorldState')
    multiply = function(source, 'damage_mulss')
    fixture = CPP.replace(CANDIDATE.removeprefix('src/'), HEADER.removeprefix('src/'))
    fixture = fixture.replace('    using halo2::physics_world_runtime_detail::WorldState::WorldState;\n};',
                              '    using halo2::physics_world_runtime_detail::WorldState::WorldState;\n'
                              '    bool selected_observation_pcs{};\n};\n' + resolver + '\n' + multiply)
    fixture = fixture.replace('SourcePhysicsContactImage::TitleUpdate15};',
                              'row.at("tu15").get<bool>() ? SourcePhysicsContactImage::TitleUpdate15 '
                              ': SourcePhysicsContactImage::MapPack11};')
    fixture = fixture.replace('    state.load(seed);',
                              '    state.load(seed);\n    state.selected_observation_pcs = row.at("selected").get<bool>();')
    exit = f'    return s.image == SourcePhysicsContactImage::TitleUpdate15 ? {END:#x}u : {END-SHIFT:#x}u;'
    preamble = '#include "physics/runtime/physics_world_runtime_internal.hpp"\n'
    return preamble + fixture.replace('@BOUND@', bound).replace('@EXITS@', exit), sha(bound.encode())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    pins = {path: sha(Path(path).read_bytes()) for path in (OWNER, HEADER, OBSERVATION)}
    fixture, owner = driver(Path(OWNER).read_text())
    cpp, binary = scratch / 'verify.cpp', scratch / 'verify'
    cpp.write_text(fixture)
    compiler = ['c++', '-std=c++20', '-O2', '-frounding-math', '-ffp-contract=off', '-Iinclude', '-Isrc',
                str(cpp), '-o', str(binary)]
    subprocess.run(compiler, check=True)
    results = {}
    for name, path, digest, delta, literal in (
        ('tu15', NEW_DEFAULT, NEW_PIN, 0, 0x46a0ec), ('map_pack_11', DISC, DISC_PIN, SHIFT, 0x46504c),
    ):
        image = Xbe(path)
        assert sha(image.data) == digest
        work = scratch / name
        work.mkdir()
        traits = image.read(literal, 4)
        constants = ((literal, traits),)
        start, end = START - delta, END - delta
        commands = create_hardware_probe(image, work, start, end, (end,), constants)
        cases = []
        for label, initial, gp, xmm in controls(struct.unpack('<f', traits)[0]):
            expected = original_case(image, work, initial, label, start, end, (end,), constants, gp, xmm)
            for selected in ((True, False) if name == 'tu15' else (False,)):
                witness = expected if selected or delta else {
                    **expected, 'trace': [pc-SHIFT for pc in expected['trace']],
                    'stores': [[pc-SHIFT, *event] for pc, *event in expected['stores']],
                }
                cases.append(dict(name=f'{label}_{selected}', initial=[(a, list(raw)) for a, raw in initial],
                                  gp=gp, xmm=xmm, expected=witness, tu15=not delta, selected=selected))
        data = work / 'cases.json'
        data.write_text(json.dumps(dict(cases=cases, constants=[(address, list(raw)) for address, raw in constants])))
        subprocess.run([binary, data], check=True)
        results[name] = dict(original_xbe_sha256=digest, original_range=[start, end],
                             original_bytes_sha256=sha(image.read(start, end-start)), cases=len(cases),
                             instructions=sum(len(c['expected']['trace']) for c in cases),
                             stores=sum(len(c['expected']['stores']) for c in cases), commands=commands)
    assert all(sha(Path(path).read_bytes()) == digest for path, digest in pins.items())
    report = dict(passed=True, profiles=results, source_sha256=pins, installed_branch_sha256=owner,
                  exact_abi_and_memory=True, no_instruction_patches=True, compiler=compiler,
                  scope='Isolated body-health arithmetic, publication, and immunity floor. Original bytes and controlled entry values.',
                  scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(sum(row['cases'] for row in results.values()), 'paired and selected body-health cases matched')


if __name__ == '__main__':
    main()
