#!/usr/bin/env python3
"""Validate the complete TU1.5 live convex process and its seven call boundaries."""

import native_convex_process_prefix_2f8b60_replacements as binding
import native_tu15_sse_test_oracle as sse
import specialize_native_operands as operands
from native_tu15_update_validation import ROOT, validate

UNITS = {'src/physics/physics_live_support_tu15_generated.cpp': 'live'}
SOURCE = ROOT / next(iter(UNITS))
CODE = {'2f8b60': [(0x2f8b60,843,'ce7999c60cae1acf2392b7a5899bb07f9d02a127634f23ba5be33099cdf49c37')]}


def fixture(image, arithmetic):
    source = SOURCE.read_text()
    raw = binding.function(source, binding.NAME)
    prepared, _ = operands.group_literal_stack_pops(operands.INSTRUCTION.sub(r's.instruction_literal(\1);', raw))
    assert binding.digest(prepared) == binding.PREPARED_PIN
    original = sse.original_arithmetic(raw, image, arithmetic, 12)
    compiler_input = source.replace(raw, prepared)
    installed, admitted = binding.install(source, compiler_input)
    assert admitted and binding.install(source, installed) == (installed, True)
    wrapper = binding.function(installed, binding.NAME)
    oracle = binding.reference(prepared)
    assert installed.count(oracle) == 1 and wrapper == binding.WRAPPER
    for damaged in (compiler_input.replace(binding.COMPOSE_ROUTE, '', 1),
                    compiler_input.replace(binding.CALL_SITE, '', 1),
                    compiler_input.replace(binding.FIXED_IMAGE, '', 1),
                    installed.replace('clocks.read(s)', 'clocks.read()', 1)):
        try:
            binding.install(source, damaged)
        except ValueError:
            continue
        raise AssertionError('Changed convex contact input was admitted')
    return '\n'.join(('namespace live {', original, oracle, wrapper.replace(binding.NAME, 'update_2f8b60'), '}'))


if __name__ == '__main__':
    validate(__doc__, __file__, 'tests/native_tu15_live_convex_process_tests.cpp',
             binding, UNITS, CODE, 248,
             ('physics/runtime/native_tu15_convex_process_frame.hpp',
              'push(0x2f8e67,gp[edx])', 'push(0x2f8e67,gp[eax])'),
             headers=('tools/native_model_marker_lookup_replacements.py',
                      'src/physics/runtime/native_tu15_matrix_leaves.hpp',
                      'src/physics/runtime/native_tu15_register_block.hpp',
                      'src/physics/runtime/native_tu15_portal_predicate_leaves.hpp',
                      'src/physics/runtime/native_tu15_convex_process_prefix.hpp',),
             constants=((0x46a0e8, '00000000'), (0x46a180, '6f12833a'), (0x46a190, 'cdcc8c3f'),
                        (0x2e4645, 'c20800'), (0x30f6dd, 'c21400'), (0x30d38e, 'c20c00'),
                        (0x2e47a4, 'c20800'), (0x30ce02, 'c3'), (0x30d190, 'c3'), (0x30ca98, 'c3')),
             custom=fixture, entries=lambda path: {'2f8b60': binding.WRAPPER})
