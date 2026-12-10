"""Bind the TU1.5 authored impact-effect scale selector."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


ENTRY = '10070c'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_impact_scale.hpp"\n'
DETAIL = 'halo2::native_projectile_impact_scale'
SPAN = re.compile(r'^L10070c:[\s\S]*?(?=^L100756:)', re.M)
RAW_PIN = '31405f746d5d824ebf7f5bc5f02a470ae71ef95d7264eaa8c33ff5683adcac4d'
PREPARED_PIN = 'd55cae38edf85b5dffd51fa41ac91add4313838aff8c6887fce28e912ded3a47'
BOUND = f'L{ENTRY}:\n    {DETAIL}::select(s);\n'


def install(canonical, prepared):
    original_owner = function(canonical, 'run_ffa60')
    owner = function(prepared, 'run_ffa60')
    original = SPAN.search(original_owner)
    current = SPAN.search(owner)
    if not original or not current or digest(original[0]) != RAW_PIN:
        raise ValueError('Original projectile impact scale changed')
    labels = re.findall(r'^L([0-9a-f]+):', original[0], re.M)
    outside = original_owner[:original.start()] + original_owner[original.end():]
    incoming = set(labels).intersection(re.findall(r'goto L([0-9a-f]+);', outside))
    literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    if labels != [ENTRY, '10073d', '10074a'] or incoming != {ENTRY} or digest(literal) != PREPARED_PIN:
        raise ValueError('Original projectile impact scale routing changed')
    if current[0] == BOUND and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != literal or INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Unexpected prepared projectile impact scale')
    replaced = owner[:current.start()] + BOUND + owner[current.end():]
    return INCLUDE + prepared.replace(owner, replaced, 1), [ENTRY]
