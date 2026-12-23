"""Exercise marker, weapon, shape and rendering reads on synthetic dispatcher frames."""
import json
import os
import platform
import subprocess
import sys
import tempfile
import unittest
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from native_execution_report import frame_loop


def expected_rows(scalars):
    expected = Counter()

    def case(index, cursor, views, copies=()):
        if index >= 22:
            target = 0x171440 if index < 26 else 0x1681c0
        elif index >= 13:
            target = 0x2f4990 if index in (18, 19) else 0x2f88d0
        elif index >= 10:
            target = 0x179230
        else:
            target = {8: 0x145560, 9: 0x108a70}.get(index, 0xbad60)
        for offset, size in views:
            expected[index, target, 0, cursor, offset, size, 1] += 1
        if scalars:
            for offset, size in copies:
                expected[index, target, 0, cursor, offset, size, 2 if size <= 4 else 0] += 1

    # A real capacity read and a subsequent policy refusal after all three
    # fields have been read. One grant covers two separate words.
    case(1, 0x1e11f2, [(12, 2)], [(12, 2)])
    case(2, 0x1e11f2, [(0, 8), (20, 2)], [(0, 4), (4, 4), (20, 2)])
    # Signed node and the four matrix coefficients that start below S+68.
    case(3, 0x144a5c, [(48, 2), (52, 52)], [(48, 2), (52, 4), (56, 4), (60, 4), (64, 4)])
    left = [(8, 4), (12, 4), (16, 8), (24, 4), (28, 8), (36, 4), (40, 8), (48, 4), (52, 8)]
    case(4, 0x1e12e6, [(4, 4), (8, 52)], [(4, 4), *left])
    case(5, 0x1e12e6, [(8, 52)])              # Destination only
    case(6, 0x1e12e6, [(8, 52), (8, 52)])     # Overlapping destination declined
    case(7, 0x1e12e6, [(8, 52), (8, 52)], [*left, *((i, 4) for i in range(8, 60, 4))])
    # Call the common transform body with a test sink that changes the data
    # and cursor at the real store sites. Preloading B would fail this check.
    for cursor, offsets in ((0x145564, (4, 44, 48, 52, 40)), (0x1455d2, (36, 32, 28)),
                            (0x145605, (24, 20, 16)), (0x145638, (12, 8))):
        case(8, cursor, [], [(i, 4) for i in offsets])
    # Weapon prepare and an aliased read are grants only.
    case(9, 0x108a50, [(0, 16), (4, 4), (6, 2), (8, 4)], [(4, 4), (6, 2)])
    # The page-crossing UnitView grants the whole row, but only three words
    # are consumed. The short region takes the original provider path once.
    case(11, 0x1793af, [(56, 989)])
    for cursor, offset in ((0x1793b4, 64), (0x1793b7, 60), (0x1793ba, 56)):
        case(10, cursor, [], [(offset, 4)])
        case(11, cursor, [], [(offset, 4)])
        expected[12, 0x179230, 0, cursor, offset, 4, 0] += 1
    # The 186965 caller's sphere is at S+52. The second grant can supply
    # up to three reads. Each checked virtual slot can short-circuit.
    case(13, 0x2f8950, [(52, 4)])
    for index, copies in ((14, 2), (15, 3), (16, 4), (17, 4)):
        case(index, 0x2f8950, [(52, 4)] * 2, [(52, 4)] * copies)
    case(18, 0x2f4a05, [(64, 4)], [(64, 4)])  # Case 19 fails before radius
    case(20, 0x2f8966, [(52, 4)], [(52, 4)])
    case(21, 0x2f8966, [(52, 4)])
    # A page-crossing view can service the read. Two adjacent regions
    # require a provider read. Replay (25) uses the original scalar path.
    for index in (22, 23, 24, 25, 26, 27, 28):
        target, start, end, offset = ((0x171440, 0x171443, 0x1715a4, 0) if index < 26
                                     else (0x1681c0, 0x1681c6, 0x1681d7, 16))
        if index in (24, 28):
            expected[index, target, 0, start, 4, 4, 0] += 1
        else:
            case(index, start, [(4, 4)] if index in (23, 27) else [], [(4, 4)])
        case(index, end, [(offset, 4)] if index in (24, 28) else [], [(offset, 4)])
    return [[*key, value] for key, value in sorted(expected.items())]


class MarkerReadTests(unittest.TestCase):
    @unittest.skipUnless(platform.machine().lower() in ('x86_64', 'amd64'), 'native x86-64 kernels')
    def test_marker_reads(self):
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        runtime = ['src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
                   'src/runtime/native_execution_accounting.cpp', 'src/assets/cache_file_snapshot.cpp',
                   'src/physics/native_tu15_contact_features_handoff.cpp']
        with tempfile.TemporaryDirectory(dir=os.getenv('HALO2_TEST_SCRATCH')) as work:
            exe = Path(work) / 'marker'
            paths = [Path(work) / name for name in ('before', 'after', 'final')]
            for scalars in (True, False):
                with self.subTest(scalars=scalars):
                    flags = ['-DHALO2_ACCOUNT_NATIVE_SCALARS=1'] if scalars else []
                    subprocess.run(['c++', '-std=c++20', '-O2', '-ffp-contract=off', '-pthread',
                                    '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
                                    '-Iinclude', '-Isrc', '-DHALO2_ACCOUNT_NATIVE_STACK=1', *flags,
                                    'tests/native_frame_marker_reads_tests.cpp', *runtime, '-o', exe],
                                   cwd=ROOT, check=True)
                    subprocess.run([exe, *paths[:2]], check=True,
                                   env=dict(env, HALO2_NATIVE_EXECUTION_REPORT=str(paths[2]),
                                            HALO2_NATIVE_EXECUTION_EDGES='1', HALO2_NATIVE_EXECUTION_FRAMES='1',
                                            HALO2_NATIVE_EXECUTION_OPERANDS='1'))
                    delta = frame_loop(*(json.loads(p.read_bytes()) for p in paths))
                    self.assertEqual(delta['stack_operands']['rows'], expected_rows(scalars))
                    for p in paths:
                        p.unlink()


if __name__ == '__main__':
    unittest.main()
