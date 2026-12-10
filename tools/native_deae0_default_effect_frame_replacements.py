"""Bind the two original entries into DEAE0's default effect frame."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df49f'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_default_effect_frame.hpp"\n'
DETAIL = 'halo2::native_deae0_default_effect_frame'
SPAN = re.compile(r'^Ldf49f:[\s\S]*?(?=^Ldf542:)', re.M)
ORIGINAL = '376e14fda403729d008d40d0035a33ea2dbb16b4b879f118dd65c6638f6db0f6'
PREPARED = 'd1a4ad7825c6c54410f2d1447255a94a45ec6d08be4559a6d3c37a03686260ec'
RESUMES = (
    'df4a3', 'df4b1', 'df4b7', 'df4c7', 'df4d0', 'df4da', 'df4e3', 'df4ec',
    'df4f6', 'df4ff', 'df508', 'df510', 'df512', 'df515', 'df518', 'df522',
    'df528', 'df52c', 'df530', 'df534', 'df53d',
)


def bound_stage(reference):
    if len(CALLBACK.findall(reference)) != 29:
        raise ValueError('Original DEAE0 default effect frame changed')
    for operation, helper in (('_mm_mul_ss', 'ordered_mul_ss'), ('_mm_add_ss', 'ordered_add_ss')):
        if reference.count(operation+'(') != 3:
            raise ValueError('Original DEAE0 default effect arithmetic changed')
        reference = reference.replace(operation+'(', f'{DETAIL}::{helper}(')
    reference = reference.replace('Ldf49f: ', '', 1)
    routes = ['    case 0xdf542u: goto Ldf542;\n']
    for pc in RESUMES:
        label = f'L_deae0_default_frame_resume_{pc}'
        marker = f's.instruction_literal(0x{pc}u);'
        if reference.count(marker) != 1:
            raise ValueError(f'DEAE0 default effect resume changed at {pc}')
        reference = reference.replace(marker, f'{label}: {marker}', 1)
        routes.append(f'    case 0x{pc}u: goto {label};\n')

    def hook(entry, select_default_vector):
        return (f'{entry}:\n    switch ({DETAIL}::run(s, {select_default_vector})) {{\n'
                '    case 0: break;\n' + ''.join(routes) +
                '    default: throw std::logic_error("Unexpected DEAE0 default effect continuation");\n'
                '    }\n')

    # The retained first route must fall through to the retained second entry.
    reference = reference.replace('Ldf4b1: ',
                                  'goto L_deae0_default_frame_resume_df4b1;\n' + hook('Ldf4b1', 'false'), 1)
    return hook('Ldf49f', 'true') + reference


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if not phase or not current or digest(phase[0]) != ORIGINAL:
        raise ValueError('Canonical DEAE0 default effect frame changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    if digest(reference) != PREPARED:
        raise ValueError('Prepared DEAE0 default effect frame changed')
    bound = bound_stage(reference)
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != reference or INCLUDE in output or output.count(owner) != 1:
        raise ValueError('Prepared DEAE0 default effect frame ingress changed')
    body = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
