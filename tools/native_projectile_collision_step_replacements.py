"""Replace the TU1.5 projectile's fraction and hit-point update."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK


ENTRY = 'fe855'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_collision_step.hpp"\n'
BOUND = '    halo2::native_projectile_collision_step::advance_to_hit(s);\n'
SPAN = re.compile(
    r'^(?:[^\n]*instruction(?:_literal)?\(0xfe855u\);[^\n]*\n|'+re.escape(BOUND)+r')'
    r'[\s\S]*?(?=^Lfe8ee:)', re.M)
RAW_PIN = 'e64154d25791ed40d4ad233bf23186b0f3d4dcc1a61f313698bf5927c067d5c8'
LITERAL_PIN = '4264ee1bacefd0821ededd016dc6532a6b7cb9bdd1cfe324013fd6fb6d6ec4f2'


def install(canonical, prepared):
    original = SPAN.search(function(canonical, 'run_fdeb0'))
    owner = function(prepared, 'run_fdeb0')
    current = SPAN.search(owner)
    if not original or not current or digest(original[0]) != RAW_PIN:
        raise ValueError('Original projectile hit fraction phase changed')
    literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', original[0])
    if digest(literal) != LITERAL_PIN or re.search(r'^L[0-9a-f]+:', literal, re.M):
        raise ValueError('Prepared projectile hit fraction routing changed')
    if current[0] == BOUND and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if current[0] != literal or INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Unexpected prepared projectile hit fraction phase')
    replaced = owner[:current.start()] + BOUND + owner[current.end():]
    return INCLUDE + prepared.replace(owner, replaced, 1), [ENTRY]
