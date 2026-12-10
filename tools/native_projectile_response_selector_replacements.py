"""Bind the TU1.5 FFA60 authored material response selector."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_response_selector.hpp"\n'
ENTRY = 'fffb0'
SPAN = re.compile(r'^Lfffb0:[\s\S]*?(?=^L100118:)', re.M)
CANONICAL_PIN = '223c95b9a0e738b560efdb3c0bc79bf71a52fa2f6b76b804272489ec27359336'
PREPARED_PIN = '5d134d84e16a53158960072e299115c4f598449e7fc252537c1ea7e66c674e5c'
ROUTES = ('100118', '100129', '100130', '100137', '10013e', '100145', '100192')
BOUND = (
    'Lfffb0:\n'
    '    switch (halo2::native_projectile_response_selector::choose(s)) {\n'
    + ''.join(f'    case 0x{pc}u: goto L{pc};\n' for pc in ROUTES)
    + '    default: throw std::runtime_error("Required original solver dispatch target unavailable");\n'
    '    }\n'
)


def install(canonical, prepared):
    original_owner = function(canonical, 'run_ffa60')
    owner = function(prepared, 'run_ffa60')
    original = SPAN.search(original_owner)
    current = SPAN.search(owner)
    if not original or not current or digest(original[0]) != CANONICAL_PIN:
        raise ValueError('Original material response selector changed')
    labels = set(re.findall(r'^L([0-9a-f]+):', original[0], re.M))
    outside = original_owner[:original.start()] + original_owner[original.end():]
    incoming = labels.intersection(re.findall(r'goto L([0-9a-f]+);', outside))
    if incoming != {ENTRY}:
        raise ValueError('Original material response selector entry changed')
    literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    if digest(literal) != PREPARED_PIN:
        raise ValueError('Prepared material response selector changed')
    if current[0] == BOUND and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != literal or INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Unexpected prepared material response selector')
    replaced = owner[:current.start()] + BOUND + owner[current.end():]
    return INCLUDE + prepared.replace(owner, replaced, 1), [ENTRY]
