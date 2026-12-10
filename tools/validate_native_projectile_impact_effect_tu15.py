#!/usr/bin/env python3
"""Compare the native projectile impact effect request with Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_impact_effect_replacements import BOUND, DETAIL, END, ROUTES, SPAN
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


BODY, FRAME = STACK + 0x1000, STACK + 0x800
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_impact_effect.hpp'
INSTALLER = 'tools/native_projectile_impact_effect_replacements.py'
FIXTURE_EXPRESSION = f'0x{",0x".join(ROUTES)}'


def snapshots(report, source):
    cases = {entry: [] for entry in ROUTES}

    def capture(cpu, pc, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        initial = [(FRAME, bytes(cpu.mem_read(gp[4], 0x248))),
                   (BODY + 0x12c, bytes(cpu.mem_read(gp[3] + 0x12c, 4)))]
        gp[3:6] = BODY, FRAME, HIT
        rows = cases[f'{pc:x}']
        rows.append((f'{rifle}_{len(rows)}', initial, gp, xmm))

    replay_authored(report, source, f'  if a in ({FIXTURE_EXPRESSION}): capture_effect(g, a, rifle)',
                    {'capture_effect': capture})
    assert cases['10013e'] and cases['100145']
    return cases


def controls():
    gp = list(INITIAL_GP)
    gp[3:6] = BODY, FRAME, HIT
    for index, flags in enumerate((0, 0x83810820)):
        initial = [(BODY + 0x12c, struct.pack('<I', flags)),
                   (FRAME + 0x244, struct.pack('<I', 0x14000000 + index)),
                   (FRAME + 0x4c, struct.pack('<I', 0x91800000 | flags)),
                   (FRAME + 0x38, struct.pack('<I', 0x84620000 | flags))]
        yield f'control_{index}', initial, gp, INITIAL_XMM


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-flight', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source = args.original_flight.with_name('original-flight-probe.py')
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    authored = snapshots(args.original_flight, source)
    results = {}
    for kind, entry in enumerate(ROUTES):
        work = scratch / entry
        work.mkdir()
        start, end = int(entry, 16), int(END, 16)
        commands = create_hardware_probe(image, work, start, end, (end,), ())
        cases = []
        for tag, initial, gp, xmm in [*authored[entry], *controls()]:
            expected = original_case(image, work, initial, tag, start, end, (end,), (), gp, xmm)
            cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                              xmm=xmm, expected=expected))
        prepared = verify_prepared(work, cases, (), CANDIDATE, INSTALLER, entry, SPAN,
                                   f'{DETAIL}::select<{kind}>(s)', (end,), prepared_dir=scratch,
                                   probe_branch=f'goto L{entry};\n' + BOUND)
        assert prepared['prepared_branch_sha256'] == sha(BOUND.encode())
        prepared['commands'] = commands + prepared['commands']
        results[entry] = dict(original_range=[start, end], original_bytes_sha256=sha(image.read(start, end-start)),
                              cases=len(cases), authored_abi_samples=len(authored[entry]),
                              instructions=sum(len(case['expected']['trace']) for case in cases),
                              stores=sum(len(case['expected']['stores']) for case in cases), **prepared)
    report = dict(passed=True, phases=results, original_xbe_sha256=NEW_PIN,
                  source_probe_sha256=sha(source.read_bytes()), exact_abi_and_memory=True,
                  scope='Six material-response effect selection targets and presentation request arguments through the 1027D0 boundary.',
                  no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
