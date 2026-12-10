"""Bind the TU1.5 impact speed and incident-direction owner."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


ENTRY = 'ffabb'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_incident_vector.hpp"\n'
BOUND = '    halo2::native_projectile_incident_vector::normalize(s);\n'
SPAN = re.compile(r'^(?:[^\n]*instruction(?:_literal)?\(0xffabbu\);[^\n]*\n|' + re.escape(BOUND) +
                  r')[\s\S]*?(?=^Lffb58:)', re.M)
ORIGINAL = 'a7e65e750ef78b0a11b4621e2cd604eaba145dd58a033c88fcdfe0bfbcfb5e49'
PREPARED = 'b739bd6b8348b2ad91fd269a795f9de19e441359d725fd669e53f8e92913093c'


def install(canonical, prepared):
    raw_owner = function(canonical, 'run_ffa60')
    owner = function(prepared, 'run_ffa60')
    raw = SPAN.search(raw_owner)
    current = SPAN.search(owner)
    if not raw or not current or digest(raw[0]) != ORIGINAL:
        raise ValueError('Original projectile incident-vector owner changed')
    labels = set(re.findall(r'^L([0-9a-f]+):', raw[0], re.M))
    outside = raw_owner[:raw.start()] + raw_owner[raw.end():]
    if labels.intersection(re.findall(r'goto L([0-9a-f]+);', outside)):
        raise ValueError('Original projectile incident-vector owner has an external entry')
    literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', raw[0])
    if digest(literal) != PREPARED:
        raise ValueError('Original projectile incident-vector routes changed')
    if current[0] == BOUND and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != literal or INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Prepared projectile incident-vector owner changed')
    replaced = owner[:current.start()] + BOUND + owner[current.end():]
    return INCLUDE + prepared.replace(owner, replaced, 1), [ENTRY]
