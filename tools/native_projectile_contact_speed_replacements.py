"""Bind the TU1.5 post-impact projectile speed and stop checks."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


ENTRY = '1005c9'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_speed.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_speed'
SPAN = re.compile(r'^L1005c9:[\s\S]*?(?=^[^\n]*instruction(?:_literal)?\(0x10066cu\);)', re.M)
RAW_PIN = '00677c591abb86e1197db72f159501e5ca90ad4ac4563e622ebc6d2bc88bfb18'
PREPARED_PIN = '4c499c516d596498554d434e89c441a3e06d749775165bd810503b3b24e0f93f'
BOUND = f'L{ENTRY}:\n    if (!{DETAIL}::needs_stop_check(s)) goto L10070c;\n'


def install(canonical, prepared):
    original_owner = function(canonical, 'run_ffa60')
    owner = function(prepared, 'run_ffa60')
    original = SPAN.search(original_owner)
    current = SPAN.search(owner)
    if not original or not current or digest(original[0]) != RAW_PIN:
        raise ValueError('Original projectile contact speed changed')
    labels = re.findall(r'^L([0-9a-f]+):', original[0], re.M)
    outside = original_owner[:original.start()] + original_owner[original.end():]
    incoming = set(labels).intersection(re.findall(r'goto L([0-9a-f]+);', outside))
    literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    if labels != [ENTRY, '100642'] or incoming != {ENTRY} or digest(literal) != PREPARED_PIN:
        raise ValueError('Original projectile contact speed routing changed')
    if current[0] == BOUND and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != literal or INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Unexpected prepared projectile contact speed')
    replaced = owner[:current.start()] + BOUND + owner[current.end():]
    return INCLUDE + prepared.replace(owner, replaced, 1), [ENTRY]
