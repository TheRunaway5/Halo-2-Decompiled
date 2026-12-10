"""Bind the nine DEAE0 orientation setup sites with both direct TU1.5 children."""

import re

from native_deae0_attachment_delta_replacements import ENTRY_LABEL as JOIN
from native_deae0_attachment_record_replacements import JOIN as ENTRY_LABEL
from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import CALLBACK, ORIGINAL_CALLBACK


ENTRY = 'df1cd'
INCLUDE = '#include "physics/runtime/native_tu15_deae0_attachment_orientation.hpp"\n'
DETAIL = 'halo2::native_deae0_attachment_orientation'
ORIGINAL = 'ff1578b13ff3ed1eced728fcc969f54ea2f3f89f55f18d2e4d66f443da6e275e'
PREPARED = 'aed0ca1dc72d8f097098151e31fd327a6b8065223c336c88daea0f2b3120cf0a'
SITES = ('df1cd', 'df1d2', 'df1d4', 'df1d5', 'df1d9', 'df1da', 'df1de', 'df1df', 'df1e1')
CALLS = (('df1cd', '11fa50', 'df1d2'), ('df1e1', 'e18d0', 'df1e6'))
CHILD_PINS = {'11fa50': '029fa204777ab05f732e1cd59a76516a97ff4eff1364eae0595a30e4dc46277d',
              'e18d0': '03c51b74a6c5b40d0187a36f729d970d8da4c30600807011b2710d64af4d849f'}
SITE = r'(?:if\(s\.services\.instruction\)\{s\.services\.instruction|s\.instruction_literal)'
SPAN = re.compile(rf'^(?:{ENTRY_LABEL}:|{SITE}\(0xdf1cdu\);)[\s\S]*?(?=^(?:{JOIN}:|{SITE}\(0xdf1e6u\);))', re.M)


def bound_stage(reference):
    if (digest(reference) != PREPARED or tuple(CALLBACK.findall(reference)) != SITES or
            any(reference.count(f's.push(0x{site}u,0x{resume}u);run_{child}(s);') != 1
                for site, child, resume in CALLS) or reference.count('s.push(') != 5):
        raise ValueError('Prepared DF1CD orientation sites or direct children changed')
    rollback = reference.replace('s.push(', 'halo2::native_two_bone_solve::push_word(s,')
    return (f'{ENTRY_LABEL}:\n    if ({DETAIL}::run(s,\n'
            '        [](auto &v) { run_11fa50(v); }, [](auto &v) { run_e18d0(v); })) '
            f'goto {JOIN};\n' + rollback)


def install(canonical, output):
    original = function(canonical, 'run_deae0')
    owner = function(output, 'run_deae0')
    phase, current = SPAN.search(original), SPAN.search(owner)
    if (not phase or not current or digest(phase[0]) != ORIGINAL or output.count(owner) != 1 or
            any(digest(function(canonical, 'run_' + child)) != pin for child, pin in CHILD_PINS.items())):
        raise ValueError('Canonical DF1CD orientation or exact child owner changed')
    reference = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', phase[0])
    bound = bound_stage(reference)
    if (owner.count(f'\n{ENTRY_LABEL}:') != 1 or owner.count(f'\n{JOIN}:') != 1 or
            not owner[current.end():].startswith(f'{JOIN}:\n')):
        raise ValueError('Prepared DF1CD orientation needs its stable record and delta labels')
    if current[0] == bound and output.count(INCLUDE) == 1:
        return output, [ENTRY]
    if current[0] != f'{ENTRY_LABEL}: ' + reference or INCLUDE in output:
        raise ValueError('Prepared DF1CD orientation ingress changed')
    body = owner[:current.start()] + bound + owner[current.end():]
    return INCLUDE + output.replace(owner, body, 1), [ENTRY]
