#!/usr/bin/env python3
"""Differential tests for TU1.5 seat enumeration, marker range and selection."""

import native_seat_candidate_replacements as binding
from native_tu15_update_validation import validate, memory_arithmetic, ROOT

UNITS = {'src/physics/physics_live_support_tu15_generated.cpp': 'live'}
CODE = {
    'caf20': [(0xcaf20, 306, '8a14a0f627930740dcf9c5ae7d8eed2bfd51745731a41a412b37e7eb12c0e4ce')],
    'cb520': [(0xcb520, 441, 'a0430506f953441964e0810214bf2f1a564b8fb94ad54372c57c38df5e2c67ae')],
    'c9490': [(0xc9490, 182, '79fca50b8ea1182e568f72f9aa17d1221e90f8ade35b357a0c86a239a19be92a')],
    'cb090': [(0xcb090, 152, '13ef8b5fbbfa65a41b73f29f2a763bf2f39a9887c9e5f8f2fdc596e51d991cce'),
              (0xcb130, 670, '6fa309ad8d55204271d1af5c16917551ae080f722135009e2c7cc01adbea1e15')],
}


def prepare(entry, source, image, sites):
    if entry in ('cb520', 'cb090'):
        return memory_arithmetic(source, image, sites, 1)
    return source


def check_scope():
    original = (ROOT / next(iter(UNITS))).read_text()
    output, entries = binding.install(original, original)
    assert entries == list(binding.CALLS) and output.count(binding.ENTRY) == 1
    for invalid in (output.replace(binding.ENTRY, binding.ENTRY + ' '),
                    output.replace('run_cb520(WorldState &s)', 'run_cb520(WorldState& s)')):
        try:
            binding.scope_entry(original, invalid)
        except ValueError:
            pass
        else:
            raise AssertionError('accepted a changed seat group or public entry')
    output = binding.scope_entry(original, output)
    assert output.count(binding.NATIVE_ENTRY) == 1
    assert binding.public_digest(output) == binding.SCOPED[binding.PUBLIC]
    damaged = original.replace(binding.ENTRY, binding.ENTRY + ' ')
    assert binding.install(original, damaged) == (damaged, [])
    assert binding.install(damaged, original) == (original, [])
    changed = original.replace(binding.ENTRY, binding.ENTRY.replace('scope(fp)', 'scope( fp )'))
    assert binding.install(original, changed) == (changed, [])
    assert binding.install(changed, original) == (original, [])


if __name__ == '__main__':
    check_scope()
    validate(__doc__, __file__, 'tests/native_tu15_seat_candidates_tests.cpp',
             binding, UNITS, CODE, 506,
             ('gameplay/units/native_tu15_seat_candidates.hpp',
              'store(0xcaf4b,gp[esp]+8,4,gp[ebx])', 'store(0xcaf4b,gp[esp]+8,4,0)'),
             operations={'cb520': 2}, prepare=prepare,
             constants=[(0x46a0d0, '0000803f'), (0x46a0ec, '17b7d138'),
                        (0x46a2ec, 'db0f4940'), (0x449fd4, '0000c03f')],
             headers=['src/physics/runtime/native_tu15_register_block.hpp',
                      'src/physics/runtime/native_tu15_live_support_fp_scope.hpp',
                      'tests/native_tu15_observed_frame_cases.hpp'])
