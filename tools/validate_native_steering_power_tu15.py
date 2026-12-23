#!/usr/bin/env python3
"""Compare F1474 through the return at F1487 to the original TU1.5 image."""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile

from oracle_smg_firing_1_1 import Xbe
from validate_native_tu15_prt_helpers import PIN, physical_original

ROOT = Path(__file__).resolve().parents[1]
UNITS = ('tests/native_tu15_frame_steering_power_tests.cpp', 'src/runtime/source_runtime_memory.cpp',
         'src/runtime/source_runtime_host_physical_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
         'src/assets/cache_file_snapshot.cpp')
INPUTS = (*UNITS, 'tools/validate_native_steering_power_tu15.py', 'tools/validate_native_tu15_prt_helpers.py',
          'src/physics/vehicles/native_tu15_vehicle_controller.hpp',
          'src/physics/vehicles/native_tu15_vehicle_registers.hpp',
          'src/physics/vehicles/native_tu15_frame_steering_power.hpp',
          'src/physics/runtime/native_tu15_frame_steering_power_kernel.hpp',
          'src/physics/runtime/native_tu15_frame_steering_power_scope.hpp',
          'src/physics/runtime/native_tu15_frame_live_state.hpp',
          'src/physics/runtime/native_tu15_crt_pow.hpp', 'src/physics/runtime/native_tu15_crt_angle.hpp',
          'src/campaign/native_tu15_crt_x87_pow_core.hpp', 'src/campaign/native_tu15_crt_x87_pow_core_systems.hpp',
          'src/physics/runtime/physics_contact_runtime_internal.hpp', 'include/halo2/source_runtime_write_protection.hpp')
MODES = ('positive', 'subnormal', 'zero', 'zero-zero', 'odd', 'crossing')
STOP = 0xf1487


def digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def packet(stream, depth):
    data = struct.unpack('<45I10s128s', stream.read(45 * 4 + 138))
    if data[44] != depth:
        raise ValueError('unexpected native x87 depth')
    return dict(gp=list(data[:8]), eflags=data[8], xmm=[list(data[n:n+4]) for n in range(9, 41, 4)],
                fp=list(data[41:44]), x87=data[45].hex(), stack=data[46])


def decode(data):
    stream = io.BytesIO(data)
    rows, outputs = [], []
    for mode in MODES:
        for seed in range(32):
            start, end = packet(stream, 0), packet(stream, 1)
            count, = struct.unpack('<I', stream.read(4))
            stores = []
            for size in (4, 8, 8, 4, 4, 2, 4):
                address, = struct.unpack('<I', stream.read(4))
                stores.append((address, stream.read(size).hex()))
            ret, matrix, source = struct.unpack_from('<3I', start['stack'], 64)
            banks = [(start['gp'][4]-64, start['stack']), (0x473360, struct.pack('<d', 0.5)),
                     (0x48d4f4, struct.pack('<I', 1))]
            rows.append(dict(id=len(rows), name=f'steer-{mode}-{seed}', entry=0xf1474, stop_before_entries=[STOP],
                             max_steps=160, gp=start['gp'], eflags=start['eflags'], before_fp=start['fp'], live_x87=[],
                             xmm=start['xmm'], return_pc=ret, matrix=matrix, source=source,
                             banks=[dict(address=p, before=v.hex()) for p, v in banks]))
            outputs.append((end, count, stores))
    if stream.read(1):
        raise ValueError('extra native cases')
    return rows, outputs


def compare(rows, outputs, cases):
    total = 0
    for row, (end, count, stores), original in zip(rows, outputs, cases, strict=True):
        name = row['name']
        if (not original['completed'] or original['id'] != row['id'] or original.get('stopped_at') != STOP
                or any(original['executed_sites'].count(pc) != 1 for pc in
                       (0xf1482, 0x37cde8, 0x37ce0c, 0x3320c9, 0x332122, 0x37ce02))):
            raise ValueError(f'{name}: incomplete original call')
        writes = [(a['address'], a['written']) for a in original['writes']]
        for key, actual, expected in (
                ('gp', end['gp'], original['boundary_gp']), ('flags', end['eflags'], original['boundary_eflags']),
                ('xmm', end['xmm'], original['boundary_xmm']), ('fp', end['fp'], original['after_fp']),
                ('result', [end['x87']], original['boundary_x87']), ('serial', count, len(writes)),
                ('ordered power stores', stores, writes[1:8])):
            if actual != expected:
                raise ValueError(f'{name} {key}: native {actual}, original {expected}')
        for i, (a, b) in enumerate(zip(row['banks'], original['banks'], strict=True)):
            if a['address'] != b['address'] or (a['before'] if i else end['stack'].hex()) != b['after']:
                raise ValueError(f'{name}: bank {i} differs')
        total += count
    return total


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if digest(args.xbe) != PIN:
        raise ValueError('Expected the unmodified English TU1.5 executable')
    sources = {name: digest(ROOT / name) for name in INPUTS}
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as tmp:
        scratch = Path(tmp)
        cmd = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
               '-Isrc', '-Iinclude', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
               *UNITS, '-o', str(scratch / 'steering')]
        if args.sanitizers:
            cmd.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all'))
        env = dict(os.environ, TMPDIR=str(scratch))
        subprocess.run(cmd, check=True, cwd=ROOT, env=env, timeout=360)
        def sample(*options):
            return subprocess.check_output([scratch / 'steering', *options], cwd=scratch, env=env, timeout=120)
        checks = sample().decode().strip()
        data = sample('--samples')
        rows, outputs = decode(data)
        result, hardware = physical_original(Xbe(args.xbe), rows, scratch,
            entries=(0xf1474, 0x37cde8, 0x37ce0c, 0x3320c9, 0x332084, 0x37cfd1, 0x332122),
            regions=((0x60010000, 0x5000), (0x473000, 4096), (0x48d000, 4096)), capture_boundary_x87=True)
        stores = compare(rows, outputs, result['cases'])
        # Change only a bit overwritten by the two-byte control word.
        # The order check must catch it even when final memory matches.
        address, bits = outputs[0][2][4]
        modified = (int.from_bytes(bytes.fromhex(bits), 'little') ^ 1).to_bytes(4, 'little')
        outputs[0][2][4] = (address, modified.hex())
        try:
            compare(rows, outputs, result['cases'])
        except ValueError as error:
            if 'ordered power stores' not in str(error):
                raise
        else:
            raise ValueError('changed stored input was accepted')
        if any(digest(ROOT / key) != value for key, value in sources.items()):
            raise ValueError('inputs changed during comparison')
        report = dict(passed=True, checks=checks, original_xbe_sha256=PIN, hardware=hardware, modes=MODES,
                      scope='F1474 to F1487, math error flag set, no range service', cases=len(rows),
                      stores=stores, ordered_input_stores=len(rows)*7, changed_store_rejected=True,
                      samples_sha256=hashlib.sha256(data).hexdigest(), source_sha256=sources,
                      command=cmd, retained_large_artifacts=[])
        args.report.write_text(json.dumps(report, indent=2)+'\n')
        print(checks, len(rows), 'original cases,', stores, 'stores')


if __name__ == '__main__':
    main()
