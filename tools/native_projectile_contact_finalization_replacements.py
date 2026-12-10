"""Bind TU1.5 projectile contact response routing, counters, and return."""

import re

from native_model_marker_lookup_replacements import digest, function


ENTRY = '100c21'
INCLUDE = '#include "gameplay/weapons/native_tu15_projectile_contact_finalization.hpp"\n'
DETAIL = 'halo2::native_projectile_contact_finalization'
SPAN = re.compile(r'^L100c21:[\s\S]*?(?=^throw std::runtime_error\("Original solver fell outside authenticated CFG"\);)', re.M)
RAW_PIN = 'ea1d11bcee1cc8e1c9451c093cfc497d1920bbf4ee0c19aeda3350944b89a735'
PREPARED_PIN = '2b08c420c48a44f070b9142a9adbaf2c1896dfd3594f835e6a4239b4795fc6f0'
LABELS = ('100c21', '100c36', '100c6c', '100c9e', '100cc8', '100cd3', '100cd6', '100cf6')
BOUND = (f'L{ENTRY}:\n    {DETAIL}::complete(s,\n'
         '        [&](auto target) { return canonical_branch(target, s.image); },\n'
         '        [](WorldState &live) { run_102560(live); });\n'
         '    return;\n')


def install(canonical, prepared):
    original_owner = function(canonical, 'run_ffa60')
    owner = function(prepared, 'run_ffa60')
    original = SPAN.search(original_owner)
    current = SPAN.search(owner)
    if not original or not current or digest(original[0]) != RAW_PIN:
        raise ValueError('Original projectile contact finalization changed')
    labels = tuple(re.findall(r'^L([0-9a-f]+):', original[0], re.M))
    outside = original_owner[:original.start()] + original_owner[original.end():]
    incoming = set(labels).intersection(re.findall(r'goto L([0-9a-f]+);', outside))
    if labels != LABELS or incoming != {ENTRY}:
        raise ValueError('Original projectile contact finalization routing changed')
    if current[0] == BOUND and prepared.count(INCLUDE) == 1:
        return prepared, [ENTRY]
    if digest(current[0]) != PREPARED_PIN or INCLUDE in prepared or prepared.count(owner) != 1:
        raise ValueError('Unexpected prepared projectile contact finalization')
    replaced = owner[:current.start()] + BOUND + owner[current.end():]
    return INCLUDE + prepared.replace(owner, replaced, 1), [ENTRY]
