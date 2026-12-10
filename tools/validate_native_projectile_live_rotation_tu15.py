#!/usr/bin/env python3
"""Compare LiveSupport's installed 148E20 rotation with the original Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import re
import struct

from native_model_marker_lookup_replacements import function
from native_projectile_spread_perturbation_148e20_replacements import (
    ENTRY, LIVE_NATIVE, LIVE_TRIG, ORIGINAL_BODY_SHA256,
)
from validate_native_projectile_response_selector_tu15 import (
    CANONICAL, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, ROW, SEED, STACK,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME = STACK + 0x800
START, END, RET = int(ENTRY, 16), 0x149042, 0x149044
TABLE, DIRECTIONS = 0x44b8e8, 0x402
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_spread_perturbation.hpp'
ABI = 'src/gameplay/weapons/native_tu15_projectile_abi.hpp'
INSTALLER = 'tools/native_projectile_spread_perturbation_148e20_replacements.py'
SPAN = re.compile(r'(?<=static void run_148e20\(WorldState &s\) \{\n)[\s\S]*?(?=^\})', re.M)


def inputs(directions):
    vectors = ((960., 720., 0.), (0., 0., 0.), (-.75, 38.125, -1.2), (1., .2, .95))
    seeds = (0, 1, 0xffffffff, 0x12345678, 0x84c7, 0x80312ea1, 0x41fa9791, 0xee42cafe)
    for index, seed in enumerate(seeds):
        sample = (seed * 0x19660d + 0x3c6ef35f) & 0xffffffff
        row = ((sample >> 16) * DIRECTIONS) >> 16
        parallel = directions[row*12:row*12+12]
        direction = struct.pack('<3f', *vectors[index % len(vectors)])
        for in_place, vector in ((True, direction), (False, direction), (True, parallel)):
            gp = list(INITIAL_GP)
            gp[0], gp[1], gp[4], gp[7] = HIT, HIT if in_place else ROW, FRAME, SEED
            upper = (.2, -.1, .6, .5)[index % 4]
            initial = [(gp[1], vector), (FRAME, struct.pack('<I2f', RET, 0., upper)),
                       (SEED, struct.pack('<I', seed))]
            yield f'seed_{index}_in_place_{in_place}_parallel_{vector == parallel}', initial, gp


def selected_branch(canonical):
    functions = []
    for name, digest in LIVE_TRIG.items():
        original = function(canonical, name)
        assert sha(original.encode()) == digest
        functions.append(f'const auto {name} = [](' + original.split('(', 1)[1] + ';')
    body, = SPAN.findall(LIVE_NATIVE)
    core = body[:body.index('    return;')]
    return '\n'.join(functions) + '\n' + core + f'return {RET:#x}u;', body


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN and sha(image.read(START, END-START)) == ORIGINAL_BODY_SHA256
    table = image.read(TABLE, DIRECTIONS*12)
    constants = ((TABLE, table),) + tuple((addr, image.read(addr, 4)) for addr in
                                         (0x46a0c8, 0x46a0d0, 0x46a0e8, 0x46a0ec, 0x46a160))
    commands = create_hardware_probe(image, scratch, START, END, (RET,), constants)
    cases = []
    for tag, initial, gp in inputs(table):
        expected = original_case(image, scratch, initial, tag, START, END, (RET,), constants, gp, INITIAL_XMM)
        cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                          xmm=INITIAL_XMM, expected=expected))
    branch, installed = selected_branch(Path(CANONICAL).read_text())
    prepared = verify_prepared(scratch, cases, constants, CANDIDATE, INSTALLER, ENTRY, SPAN,
                               'native_tu15_projectile_spread_perturbation::perturb(', (RET,),
                               probe_branch=branch, preamble=f'#include "{ABI.removeprefix("src/")}"')
    assert prepared['prepared_branch_sha256'] == sha(installed.encode())
    prepared['commands'] = commands + prepared['commands']
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_range=[START, END],
                  original_148e20_sha256=ORIGINAL_BODY_SHA256, direction_table_sha256=sha(table),
                  abi_sha256=sha(Path(ABI).read_bytes()), cases=len(cases),
                  instructions=sum(len(row['expected']['trace']) for row in cases),
                  stores=sum(len(row['expected']['stores']) for row in cases),
                  rotated=sum(0x148f82 in row['expected']['trace'] for row in cases),
                  exact_abi_and_memory=True, no_instruction_patches=True,
                  scratch=str(scratch), retained_large_artifacts=[], **prepared)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
