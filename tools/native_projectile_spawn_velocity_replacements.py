"""Bind the TU1.5 initial velocity written into the projectile factory packet."""

import re

from native_model_marker_lookup_replacements import digest, function
from native_projectile_timer_fdf59_replacements import ORIGINAL_CALLBACK
from native_sandbox_dispatch_preservation import RESOLVER_PIN
from native_selected_operand_binding import require_selected_identity


INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_spawn_velocity.hpp"\n'
BOUND = '    halo2::native_projectile_spawn_velocity::prepare(s);\n'
SPAN = re.compile(r'^(?:[^\n]*instruction(?:_literal)?\(0x10a13bu\);[^\n]*\n|' + re.escape(BOUND) +
                  r')[\s\S]*?(?=^L10a2b0:)', re.M)
CANONICAL = '696b6a74df656d91c98ce6055cedbb52fa2db58697b0399fb644d420728e8b02'
PREPARED = '09693e6f2ec5a993538b0767294e16b0361bfe29de2225d9839f98325d229791'


def install(canonical, prepared):
    original_owner = function(canonical, 'run_109220')
    owner = function(prepared, 'run_109220')
    original = SPAN.search(original_owner)
    current = SPAN.search(owner)
    if not original or not current or digest(original[0]) != CANONICAL:
        raise ValueError('Original projectile factory velocity phase changed')
    labels = set(re.findall(r'^L([0-9a-f]+):', original[0], re.M))
    outside = original_owner[:original.start()] + original_owner[original.end():]
    if labels.intersection(re.findall(r'goto L([0-9a-f]+);', outside)):
        raise ValueError('Original projectile factory velocity phase has an external entry')
    require_selected_identity(canonical, original[0], {RESOLVER_PIN})
    literal = re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', r'\1', original[0])
    literal = ORIGINAL_CALLBACK.sub(r's.instruction_literal(\1);', literal)
    if digest(literal) != PREPARED:
        raise ValueError('Original projectile factory velocity route changed')
    if current[0] == BOUND and prepared.count(INCLUDE) == 1:
        return prepared, ['10a13b']
    if current[0] != literal or INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Prepared projectile factory velocity phase changed')
    new_owner = owner[:current.start()] + BOUND + owner[current.end():]
    return INCLUDE + prepared.replace(owner, new_owner, 1), ['10a13b']
