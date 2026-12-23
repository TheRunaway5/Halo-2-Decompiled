#!/usr/bin/env python3
"""Execute pinned Lens Draw setup differentials under tools/run_test.py (-B)."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

import native_lens_frame_setup as lens
from native_model_marker_lookup_replacements import function
from specialize_native_operands import specialize

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/rendering/effects/source_lens_draw_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_lens_frame_setup_tests.cpp'
INPUTS = (UNIT, TEST, Path(__file__), Path(lens.__file__),
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'src/rendering/effects/native_tu15_lens_frame_setup.hpp',
          ROOT / 'src/rendering/effects/native_tu15_lens_world_pass_handoff.hpp',
          ROOT / 'src/rendering/effects/native_tu15_lens_draw_binding.hpp',
          ROOT / 'src/rendering/effects/native_tu15_lens_pass_plan.hpp',
          ROOT / 'src/runtime/source_execution_lens.cpp',
          ROOT / 'src/rendering/effects/source_lens_draw_frame_tu15.cpp')


def hashes():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def fixtures(scratch):
    raw = UNIT.read_text()
    output, receipt = specialize(raw)
    completed = set(lens.PINS) - {'1fd00'}
    partial = receipt['native_partial_frame_owners']
    if (output.count(lens.INCLUDE) != 1 or '1fd00' not in partial or completed.intersection(partial)
            or not completed.issubset(receipt['native_spatial_owners'])):
        raise RuntimeError('Lens setup entries missing from shared specialization')
    # Later installers can prepend their own includes to the complete unit.
    installed = output[output.index(lens.INCLUDE):]
    before = installed.replace(lens.INCLUDE, '', 1)
    for prefix in lens.PREFIX.values():
        if before.count(prefix) != 1:
            raise RuntimeError('Missing installed lens setup prefix')
        before = before.replace('    ' + prefix + '\n', '', 1)
    before = before.replace('L_lens_curve_1fd1d: ', '', 1)
    if lens.install(raw, before) != installed:
        raise RuntimeError('Lens setup differs after full specialization')

    def reject(original, prepared):
        try:
            lens.install(original, prepared)
        except ValueError:
            return
        raise RuntimeError('Accepted a modified TU1.5 lens owner')

    reject(raw, output)
    reject(raw.replace('case 0x491894u:return 0x491894u;', 'case 0x491894u:return 0u;', 1), before)
    for key in lens.PINS:
        owner = function(raw, 'run_' + key)
        reject(raw.replace(owner, owner.replace('instruction(', 'instruction( ', 1), 1), before)
        ready = function(before, 'run_' + key)
        reject(raw, before.replace(ready, ready.replace('instruction_literal(', 'instruction_literal( ', 1), 1))

    # Run the complete selected resolver and FP helpers from the canonical
    # unit, including the retained active curve and real nested setup calls.
    code = [function(raw, name) for name in ('selected', 'native_read64', 'native_single_spill')]
    for label, unit in (('translated', raw), ('candidate', output)):
        code.append('namespace ' + label + ' {')
        for key in lens.PINS:
            code.append(f'static void run_{key}(WorldState &);')
        for key in lens.PINS:
            code.append(function(unit, 'run_' + key))
        code.append('void run(Word entry, WorldState &s) { switch(entry) {')
        for key in lens.PINS:
            code.append(f'case 0x{key}u: run_{key}(s);return;')
        code.append('default:throw std::logic_error("Unexpected lens entry");} } }')
    (scratch / 'lens_frame_bodies.inc').write_text('\n'.join(code))
    (scratch / 'lens.cpp').write_text(output)
    return hashlib.sha256(output.encode()).hexdigest()


def compare_physical(path, lines, work):
    """Replay the final seven pushes before 2BCB0 on the original TU1.5 image."""
    from collections import Counter
    import struct
    from types import SimpleNamespace
    from unittest.mock import patch
    import oracle_native_campaign_screen_lifecycle_tu15 as oracle
    from research_mp_sandbox_update_functions import Xbe
    from validate_native_collection_math_tu15 import PIN, physical_original, sha
    windows = {0x1367d: 0x13691, 0x13709: 0x13720, 0x13756: 0x1376d}
    if sha(path) != PIN:
        raise ValueError('Wrong TU1.5 image')
    image = Xbe(path)

    def instructions(code, start):
        pcs = []
        end = windows[start]
        while start < end:
            pcs.append(start)
            start += code.at(start).size
        if start != end or code.at(pcs[-1]).mnemonic != 'call':
            raise ValueError('Unexpected lens boundary')
        return SimpleNamespace(code=pcs)

    rows, results = [], []
    page = 0x20300000
    def state(tokens):
        gp = [int(next(tokens)) for _ in range(8)]
        xmm = [[int(next(tokens)) for _ in range(4)] for _ in range(8)]
        flags = int(next(tokens))
        fp = [int(next(tokens)) for _ in range(3)]
        st = [next(tokens) for _ in range(int(next(tokens)))]
        return gp, xmm, flags, fp, st

    for i, line in enumerate(lines):
        tokens = iter(line.split())
        if next(tokens) != 'plan':
            raise ValueError('Missing planning sample')
        entry = int(next(tokens))
        gp, xmm, flags, fp, st = state(tokens)
        stack = bytearray(4096)
        struct.pack_into('<12I', stack, gp[4]-page-28, *(int(next(tokens)) for _ in range(12)))
        # The physical runner materializes three caller words at ESP.
        # This interval starts inside 13660, so preserve its existing
        # locals there. The actual return word is pushed at ESP - 28.
        head = struct.unpack_from('<3I', stack, gp[4]-page)
        rows.append(dict(id=i, entry=entry, return_pc=head[0], stop_before_entries=[0x2bcb0],
                         gp=gp, xmm=xmm, eflags=flags, before_fp=fp, live_x87=st,
                         banks=[dict(address=page, before=stack.hex())], matrix=head[1], source=head[2],
                         max_steps=24, strict_writes=True))
        after = state(tokens)
        args = [int(next(tokens)) for _ in range(6)]
        writes = []
        for j in range(7):
            address, value = int(next(tokens)), int(next(tokens))
            if address != gp[4] - 4*(j+1):
                raise ValueError('Unexpected push destination')
            offset = address-page
            old = stack[offset:offset+4].hex()
            struct.pack_into('<I', stack, offset, value)
            writes.append([address, old, stack[offset:offset+4].hex()])
        if next(tokens, None) is not None:
            raise ValueError('Unexpected planning sample trailer')
        results.append((after, args, writes, stack.hex()))
    kinds = Counter(row['entry'] for row in rows)
    if set(kinds) != set(windows):
        raise ValueError('Missing original planning branch')
    with patch.object(oracle, 'complete_body', instructions):
        original, _ = physical_original(image, rows, work, entries=tuple(windows),
                                        regions=((page, 4096),), capture_boundary_x87=True)
    for row, result, observed in zip(rows, results, original['cases'], strict=True):
        state_after, args, writes, stack = result
        if (not observed['completed'] or observed['stopped_at'] != 0x2bcb0 or observed['id'] != row['id']):
            raise ValueError('Wrong physical stop')
        for field, value in zip(('boundary_gp', 'boundary_xmm', 'boundary_eflags', 'after_fp', 'boundary_x87'),
                                state_after, strict=True):
            if observed[field] != value:
                raise ValueError(f"Planning sample {row['id']} {field}: {observed[field]} vs {value}")
        bank, = observed['banks']
        physical = [[w['address'], w['before'], w['written']] for w in observed['writes']]
        if bank['address'] != page or bank['after'] != stack or physical != writes:
            mismatch = [(i, a, b) for i, (a, b) in enumerate(zip(
                bytes.fromhex(bank['after']), bytes.fromhex(stack), strict=True)) if a != b]
            raise ValueError(f"Planning sample {row['id']} stack at {mismatch[:8]}, "
                             f"pushes {physical[:7]} vs {writes}")
        words = struct.unpack_from('<7I', bytes.fromhex(stack), state_after[0][4] - page)
        if words != (windows[row['entry']], *args):
            raise ValueError('The typed arguments differ from the physical call')
    if sha(path) != PIN:
        raise ValueError('TU1.5 input changed')
    return dict(instructions=sum(row['original_instructions'] for row in original['cases']),
                image=PIN, windows=windows, samples=len(rows), by_entry=kinds, writes=7*len(rows),
                arguments=6*len(rows), sample_sha256=hashlib.sha256('\n'.join(lines).encode()).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=480)
    parser.add_argument('--xbe', type=Path, help='Also replay the final three call windows on physical i386')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if args.cases < 20 or 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Use tools/run_test.py and at least 20 cases for path coverage')
    before = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as owned:
        scratch = Path(owned)
        prepared = fixtures(scratch)
        compiler = os.environ.get('CXX', 'c++')
        flags = ['-std=c++20', '-Iinclude', '-Isrc', '-I' + owned, '-fno-fast-math', '-ffp-contract=off']
        # The shipping unit uses a LiveState subclass for unrelated MMX
        # routines. Check that its concrete children also compile intact.
        subprocess.run([compiler, *flags, '-fsyntax-only', str(scratch / 'lens.cpp')], cwd=ROOT, check=True)
        flags += ['-O1' if args.sanitize else '-O2']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        binary = scratch / 'lens'
        command = [compiler, *flags, str(TEST.relative_to(ROOT)), '-o', str(binary)]
        subprocess.run(command, cwd=ROOT, check=True)
        runs = {}
        physical = None
        for mode in ('normal', 'reference', 'plan_reference', 'census'):
            env = os.environ.copy()
            for key in ('HALO2_REFERENCE_LENS_FRAME_SETUP', 'HALO2_REFERENCE_LENS_WORLD_PASS_HANDOFF',
                        'HALO2_REFERENCE_FRAME_LENS_PASS', 'HALO2_REFERENCE_LENS_FRAME_DRAW',
                        'HALO2_CENSUS_NATIVE_BRIDGES', 'HALO2_CENSUS_COUNT_NATIVE_REPORTS'):
                env.pop(key, None)
            if mode == 'plan_reference':
                env['HALO2_REFERENCE_FRAME_LENS_PASS'] = '1'
            if mode == 'reference':
                env['HALO2_REFERENCE_LENS_FRAME_SETUP'] = '1'
                env['HALO2_REFERENCE_LENS_WORLD_PASS_HANDOFF'] = '1'
            if mode == 'census':
                env['HALO2_CENSUS_NATIVE_BRIDGES'] = '1'
            cases = args.cases if mode == 'normal' else 20
            sample = args.xbe is not None and mode == 'normal'
            command_line = [str(binary), str(cases), mode] + (['samples'] if sample else [])
            p = subprocess.run(command_line, cwd=scratch, env=env, check=True, stdout=subprocess.PIPE, text=True)
            *lines, stats = p.stdout.splitlines()
            runs[mode] = json.loads(stats)
            if sample:
                physical = compare_physical(args.xbe, lines, scratch)
                if physical['samples'] != runs[mode]['plans']:
                    raise ValueError('Missing physical samples')
            print(mode, stats)
    if before != hashes():
        raise RuntimeError('Lens setup inputs changed during comparison')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(
            passed=True, cases_per_entry=args.cases, source_sha256=before, body_pins=lens.PINS,
            prepared_sha256=prepared, rejected_mutations=2 + 2 * len(lens.PINS),
            compiler=subprocess.check_output([compiler, '--version'], text=True).splitlines()[0],
            command=[s.replace(owned, '@SCRATCH@') for s in command],
            results=runs, physical=physical, retained_large_artifacts=[]), indent=2) + '\n')


if __name__ == '__main__':
    main()
