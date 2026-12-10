"""Bind short original projectile motion and rotation ingress paths."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK
from native_projectile_vector_rotation_replacements import MARK as ROTATION_LABEL


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_routes.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_routes'
INPUTS = re.compile(r'^Lfe4e1:[\s\S]*?(?=^Lfe4eb:)', re.M)
ROTATION = re.compile(
    rf'^Lfecc6:[\s\S]*?(?=^(?:{ROTATION_LABEL}|[^\n]*instruction(?:_literal)?\(0xfecd3u\);))', re.M,
)
INPUTS_PINS = ('96c36701ee4488d0ce74b42d6392cb0d38c1871e14759efd7be17e404d4cc7af',
               '51c2b0fd43ba5287746b2e07bb7c719552e27312d2f70efc9bf77daa6f9e6e3f')
ROTATION_PINS = ('6d1e4917018634aeaa0dc513b2b471ca12b8531196014cf8d824786ae59dca19',
                 '1966efc1ff37a4e199dbf97f2357fae16df9eb6ffa6db85c2a435bd0727f3a64')
ENTRIES = ['fe4e1', 'fe4e5', 'fecc6']


def inputs(reference):
    return reference.replace('Lfe4e1: ',
        f'Lfe4e1:\n    switch ({DETAIL}::load_motion_inputs(s, true)) {{\n'
        '    case 0: break;\n'
        '    case 0xfe4e5u: goto L_projectile_axis_reference;\n'
        '    case 0xfe4ebu: goto Lfe4eb;\n'
        '    default: throw std::logic_error("Unexpected projectile motion ingress continuation");\n'
        '    }\n', 1).replace('Lfe4e5: ',
        f'Lfe4e5:\n    if ({DETAIL}::load_motion_inputs(s, false)) goto Lfe4eb;\n'
        'L_projectile_axis_reference: ', 1)


def rotation(reference):
    reference = reference.removeprefix('Lfecc6: ')
    reference = reference.replace('s.instruction_literal(0xfeccdu);',
                                  'L_projectile_rotation_gate_reference: s.instruction_literal(0xfeccdu);', 1)
    return (f'Lfecc6:\n    switch ({DETAIL}::route_rotation(s)) {{\n'
            '    case 0: break;\n'
            '    case 0xfeccdu: goto L_projectile_rotation_gate_reference;\n'
            f'    case 0xfecd3u: goto {ROTATION_LABEL.removesuffix(":")};\n'
            '    case 0xfeef3u: goto Lfeef3;\n'
            '    default: throw std::logic_error("Unexpected projectile rotation gate continuation");\n'
            '    }\n' + reference)


def install(canonical, output):
    original = function(canonical, 'run_fdeb0')
    owner = function(output, 'run_fdeb0')
    prepared = owner
    installed = output.count(INCLUDE) == 1
    if prepared.count(ROTATION_LABEL+'\n') != 1 or output.count(owner) != 1:
        raise ValueError('Expected registered projectile rotation entry')
    for pattern, pins, stage in ((INPUTS, INPUTS_PINS, inputs), (ROTATION, ROTATION_PINS, rotation)):
        raw, current = pattern.search(original), pattern.search(prepared)
        if not raw or not current or digest(raw[0]) != pins[0]:
            raise ValueError('Canonical projectile contact route changed')
        reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0])
        if digest(reference) != pins[1]:
            raise ValueError('Prepared projectile contact route changed')
        bound = stage(reference)
        if installed and current[0] == bound:
            continue
        if current[0] != reference or INCLUDE in output:
            raise ValueError('Prepared projectile contact route changed')
        prepared = prepared[:current.start()] + bound + prepared[current.end():]
    return (output if installed else INCLUDE+output.replace(owner, prepared, 1)), list(ENTRIES)
